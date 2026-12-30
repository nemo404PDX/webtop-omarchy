#!/bin/bash
set -eu
unset XCURSOR_THEME QT_QPA_PLATFORMTHEME
export WAYLAND_DISPLAY=wayland-1 LIBGL_ALWAYS_SOFTWARE=1 QT_QUICK_BACKEND=software
if [[ $WEBTOP_SESSION == sway ]]; then
    exec sway -c /opt/webtop/sway.conf
fi
export PATH="/opt/sw/bin:$PATH" LD_LIBRARY_PATH="/opt/sw/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export HYPRLAND_EGL_SURFACELESS=1 AQ_WAYLAND_REFRESH_MHZ=30000
# Three workers reached the 30 Hz nested-output rate on the four-vCPU test
# host, versus about 20 delivered updates/s with two. Leave a CPU for
# the encoder and other applications; operators can override this choice.
threads=${WEBTOP_RENDER_THREADS:-auto}
if [[ $threads == auto ]]; then
    cpus=$(nproc)
    threads=$((cpus > 1 ? cpus - 1 : 1))
    if (( threads > 3 )); then threads=3; fi
fi
if [[ ! $threads =~ ^[1-9][0-9]*$ ]]; then
    echo "WEBTOP_RENDER_THREADS must be auto or a positive integer" >&2
    exit 2
fi
export GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS="$threads"
exec /opt/sw/bin/Hyprland -c /opt/webtop/hyprland.lua
