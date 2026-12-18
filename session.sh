#!/bin/sh
set -eu
cd "$(dirname "$0")"
case "${1:-}" in
    i3|sway|hyprland|omarchy) : ;;
    *) echo 'Usage: sh session.sh i3|sway|hyprland|omarchy' >&2; exit 2 ;;
esac
export WEBTOP_SESSION="$1"
if { [ "$1" = hyprland ] || [ "$1" = omarchy ]; } && [ ! -x .renderer/bin/Hyprland ]; then
    docker build --target binaries --output type=local,dest=.renderer .
fi
docker compose up -d --build
