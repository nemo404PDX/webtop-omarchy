#!/bin/sh
set -eu
cd "$(dirname "$0")"
umask 077
if [ -e .tls ]; then
  echo "Existing .tls directory. See README for renewal." >&2
  exit 1
fi
mkdir -p .tls/server
cd .tls
# Keep the one-use signing key in this shell only.
ca=$(openssl genpkey -algorithm RSA -pkeyopt rsa_keygen_bits:2048)
printf '%s\n' "$ca" | openssl req -new -x509 -key /dev/stdin -days 366 -sha256 \
  -subj "/CN=Webtop Omarchy Local $(openssl rand -hex 5)" \
  -addext 'basicConstraints=critical,CA:TRUE,pathlen:0' \
  -addext 'keyUsage=critical,keyCertSign,cRLSign' -out root.pem
openssl req -new -newkey rsa:2048 -nodes \
  -keyout server/key.pem -out server.csr -subj '/CN=localhost'
cat > extensions <<'EXT'
basicConstraints=critical,CA:FALSE
keyUsage=critical,digitalSignature,keyEncipherment
extendedKeyUsage=serverAuth
subjectAltName=DNS:localhost,IP:127.0.0.1,IP:::1
EXT
printf '%s\n' "$ca" | openssl x509 -req -in server.csr -CA root.pem -CAkey /dev/stdin \
  -set_serial "0x$(openssl rand -hex 16)" -days 365 -sha256 -extfile extensions -out server/cert.pem
unset ca
openssl verify -CAfile root.pem -purpose sslserver server/cert.pem
