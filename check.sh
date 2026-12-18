#!/bin/sh
set -eu
endpoint=$(docker compose port caddy 443)
case "$endpoint" in
  127.0.0.1:*) ;;
  *) echo "Unexpected binding: $endpoint" >&2; exit 1 ;;
esac
curl --cacert .tls/root.pem -fSs --retry 5 --retry-connrefused --max-time 5 "https://$endpoint/" -o /dev/null
curl --cacert .tls/root.pem -fsS "https://localhost:${endpoint##*:}/" -o /dev/null
docker compose exec -T -u abc desktop sh -ec '
  i3-msg -s "/config/.XDG/i3/ipc-socket.$(pgrep -x i3)" -t get_tree
' | tr ',' '\n' | grep -E '"name":".*Chromium'
