#!/bin/sh
# Read-only sample of the desktop container. Does not capture the desktop.
set -eu
cd "$(dirname "$0")"
seconds=${1:-10}
case "$seconds" in
  *[!0-9]*|0*|'') echo 'Usage: sh performance.sh [positive whole seconds]' >&2; exit 2 ;;
esac
docker compose exec -T -u 1000 desktop bash -euo pipefail -s -- "$seconds" <<'SAMPLE'
[[ ${WEBTOP_SESSION:-} == omarchy ]] || { echo "Select the Omarchy session first." >&2; exit 1; }
source /etc/profile.d/webtop.sh
export XDG_RUNTIME_DIR=/config/.XDG LD_LIBRARY_PATH=/opt/sw/lib
export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er '.[0].instance')
hyprctl monitors -j | jq -r '.[] | "\(.width)x\(.height) @ \(.refreshRate) Hz, scale \(.scale)"'
echo "Redraw mode: $(webtop-render status)"
pid=$(pgrep -nx Hyprland)
threads=$(tr '\0' '\n' <"/proc/$pid/environ" | sed -n 's/^LP_NUM_THREADS=//p')
echo "Mesa software-rendering workers: ${threads:-unknown}"
cd /sys/fs/cgroup
usage() { awk '$1=="usage_usec" {print $2}' cpu.stat; }
read -r start _ </proc/uptime
before=$(usage)
sleep "$1"
after=$(usage)
read -r end _ </proc/uptime
awk -v start="$start" -v end="$end" -v delta="$((after-before))" -v mem="$(cat memory.current)" \
  'BEGIN {printf "Average CPU over %.1f s: %.1f%% (100%% = one core)\nMemory including cache: %.0f MiB\n", end-start, delta/10000/(end-start), mem/1048576}'
SAMPLE
