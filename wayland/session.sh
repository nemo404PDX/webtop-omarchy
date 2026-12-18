#!/bin/bash
set -eu
unset XCURSOR_THEME QT_QPA_PLATFORMTHEME
export WAYLAND_DISPLAY=wayland-1 LIBGL_ALWAYS_SOFTWARE=1 QT_QUICK_BACKEND=software
if [[ $WEBTOP_SESSION == sway ]]; then
    exec sway -c /opt/webtop/sway.conf
fi
export PATH="/opt/sw/bin:$PATH" LD_LIBRARY_PATH="/opt/sw/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export HYPRLAND_EGL_SURFACELESS=1 AQ_WAYLAND_REFRESH_MHZ=30000
export GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS=2
exec /opt/sw/bin/Hyprland -c /opt/webtop/hyprland.lua
