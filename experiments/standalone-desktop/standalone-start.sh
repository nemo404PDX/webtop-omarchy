#!/bin/bash
# Experimental independent Hyprland desktop. The Selkies session owns the
# original runtime directory, D-Bus and audio; its internal display is NOT
# the parent of our compositor, and capture targets our own socket.
set -euo pipefail
unset WAYLAND_DISPLAY DISPLAY XCURSOR_THEME QT_QPA_PLATFORMTHEME
export AQ_WEBTOP_HEADLESS_SHM=1 HYPRLAND_EGL_SURFACELESS=1 LIBGL_ALWAYS_SOFTWARE=1 QT_QUICK_BACKEND=software
export PATH="/opt/sw/bin:$PATH" LD_LIBRARY_PATH="/opt/sw/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export GALLIUM_DRIVER=llvmpipe
threads=${WEBTOP_RENDER_THREADS:-auto}
if [[ $threads == auto ]]; then cpus=$(nproc);threads=$((cpus>1?cpus-1:1));if (( threads>3 ));then threads=3;fi;fi
[[ $threads =~ ^[1-9][0-9]*$ ]] || exit 2
export LP_NUM_THREADS=$threads
source /etc/profile.d/webtop.sh
webtop-init
config="$XDG_RUNTIME_DIR/webtop-standalone.lua"
cp /opt/webtop/hyprland.lua "$config"
cat >> "$config" <<'LUA'
-- Initial geometry only. The host capture client's output-management request
-- may change the headless output as its browser viewport changes.
hl.monitor({ output = "WEBTOP-CPU", mode = "1920x1080@30", position = "auto", scale = tonumber(os.getenv("WEBTOP_SCALE")) or 1 })
-- Standalone headless scheduling can stop at idle without losing a typed frame.
-- The nested renderer retains its original continuous-scheduling default.
hl.config({ debug = { vfr = os.getenv("WEBTOP_STANDALONE_VFR") ~= "0" } })
LUA
# Experimental images keep the tracer available for historical benchmark
# reproduction; daily-use candidates explicitly turn it off.
if [[ ${WEBTOP_TRACE_GL:-1} == 1 ]]; then
    LD_PRELOAD=/opt/webtop/gl-profile.so WEBTOP_GL_PROFILE_FILE=/tmp/webtop-gl-profile.csv /opt/sw/bin/Hyprland -c "$config" &
else
    /opt/sw/bin/Hyprland -c "$config" &
fi
hp=$!
trap 'kill "$hp" 2>/dev/null || true; wait "$hp" 2>/dev/null || true' EXIT
for n in $(seq 1 80); do
    export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j 2>/dev/null | jq -r --argjson pid "$hp" '.[] | select(.pid==$pid) | .instance' 2>/dev/null || true)
    if [[ -n $HYPRLAND_INSTANCE_SIGNATURE ]] && hyprctl monitors -j >/dev/null 2>&1; then break; fi
    kill -0 "$hp" 2>/dev/null || exit 1
    sleep .25
done
[[ -n $HYPRLAND_INSTANCE_SIGNATURE ]] || { echo 'Standalone compositor did not initialize'; exit 1; }
export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -er --argjson pid "$hp" '.[]|select(.pid==$pid)|.wl_socket')
if [[ $WAYLAND_DISPLAY != "${SELKIES_WAYLAND_HOST_DISPLAY:-wayland-2}" ]]; then
    echo "Unexpected standalone socket: $WAYLAND_DISPLAY" >&2; exit 1
fi
hyprctl output create headless WEBTOP-CPU
printf 'Webtop standalone CPU output on %s\n' "$WAYLAND_DISPLAY"
wait "$hp"
