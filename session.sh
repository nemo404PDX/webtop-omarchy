#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    i3|sway|hyprland|omarchy) : ;;
    *) echo 'Usage: sh session.sh i3|sway|hyprland|omarchy' >&2; exit 2 ;;
esac
export WEBTOP_SESSION="$1"
docker compose up -d --build
