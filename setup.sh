#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" != Darwin ]; then
    echo 'This bootstrap supports macOS. For other systems see README.' >&2
    exit 1
fi
if [ ! -f .tls/root.pem ]; then
    sh setup-tls.sh
fi
verify() {
    security verify-cert -c .tls/server/cert.pem -p ssl -s "$1" >/dev/null 2>&1
}
if ! verify localhost || ! verify 127.0.0.1; then
    openssl x509 -in .tls/root.pem -noout -subject -sha256 -fingerprint
    printf 'Trust this project root for HTTPS in your login Keychain? [y/N] '
    read -r answer
    case "$answer" in
        y|Y|yes|YES)
            security add-trusted-cert -r trustRoot -p ssl \
              -k "$HOME/Library/Keychains/login.keychain-db" .tls/root.pem ;;
        *) echo 'No trust settings changed.'; exit 1 ;;
    esac
    verify localhost && verify 127.0.0.1 || { echo 'Keychain verification failed.' >&2; exit 1; }
fi
if [ "${WEBTOP_RELEASE:-0}" = 1 ]; then
    docker compose pull
    docker compose up -d --no-build
else
    sh session.sh "${WEBTOP_SESSION:-omarchy}"
fi
docker compose restart caddy
endpoint=$(docker compose port caddy 443)
/usr/bin/curl -fsS --retry 8 --retry-connrefused --retry-delay 1 "https://$endpoint/" -o /dev/null
/usr/bin/curl -fsS "https://localhost:${endpoint##*:}/" -o /dev/null
echo "Ready at https://$endpoint/"
