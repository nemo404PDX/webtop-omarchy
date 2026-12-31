#!/bin/sh
# Prebuilt ARM64 Omarchy release; source-build commands remain separate.
set -eu
cd "$(dirname "$0")"
export COMPOSE_FILE=compose.yaml:compose.release.yaml
case "${1:-start}" in
    start)
        export WEBTOP_RELEASE=1
        sh setup.sh ;;
    check) sh check.sh ;;
    stop) docker compose down ;;
    *) echo 'Usage: sh release.sh [start|check|stop]' >&2; exit 2 ;;
esac
