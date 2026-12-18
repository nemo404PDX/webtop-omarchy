#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    i3|sway|hyprland) : ;;
    *) echo 'Usage: sh session.sh i3|sway|hyprland' >&2; exit 2 ;;
esac
export WEBTOP_SESSION="$1"
if [ "$1" = hyprland ] && [ ! -x .renderer/bin/Hyprland ]; then
    docker build --target binaries --output type=local,dest=.renderer .
fi
docker compose up -d --build
