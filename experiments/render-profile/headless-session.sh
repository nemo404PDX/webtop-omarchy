#!/bin/bash
# Invoked only inside an isolated trial container, never on the host.
set -euo pipefail
export HOME=/tmp/headless-home XDG_RUNTIME_DIR=/tmp/headless-runtime PATH=/opt/sw/bin:$PATH LD_LIBRARY_PATH=/opt/sw/lib
export AQ_WEBTOP_HEADLESS_SHM=1 HYPRLAND_EGL_SURFACELESS=1 LIBGL_ALWAYS_SOFTWARE=1 GALLIUM_DRIVER=llvmpipe LP_NUM_THREADS=2
mkdir -m700 "$HOME" "$XDG_RUNTIME_DIR"; unset WAYLAND_DISPLAY DISPLAY
cat > /tmp/headless.lua <<'CONF'
hl.monitor({ output="", mode="1280x720@30", position="auto", scale=1 })
hl.config({debug={disable_logs=false,vfr=false},cursor={no_hardware_cursors=1},animations={enabled=false},misc={disable_hyprland_logo=true,disable_splash_rendering=true,disable_watchdog_warning=true}})
CONF
Hyprland -c /tmp/headless.lua >/tmp/headless-render.log 2>&1 & hp=$!
trap 'kill "$hp" 2>/dev/null || true; wait "$hp" 2>/dev/null || true' EXIT
for n in $(seq 1 30); do
    export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j 2>/dev/null | jq -r '.[0].instance // empty' 2>/dev/null || true)
    [ -n "$HYPRLAND_INSTANCE_SIGNATURE" ] && break
    kill -0 "$hp" 2>/dev/null || { tail -50 /tmp/headless-render.log; exit 1; }
    sleep .5
done
[ -n "$HYPRLAND_INSTANCE_SIGNATURE" ] || { tail -60 /tmp/headless-render.log; exit 1; }
export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -er '.[0].wl_socket')
printf 'Standalone Wayland socket: %s\n' "$WAYLAND_DISPLAY"
hyprctl output create headless WEBTOP-CPU
sleep 2
hyprctl monitors -j | jq -e '.[]|select(.name=="WEBTOP-CPU")|{name,width,height,refreshRate}'
cat > /tmp/headless-text.sh <<'FIXTURE'
#!/bin/sh
for j in $(seq 1 14); do printf '\033[48;2;255;0;0m%55s\033[48;2;0;0;255m%55s\033[0m\n' ' ' ' '; done
printf 'CPU SHM HEADLESS\n'
sleep 180
FIXTURE
chmod 700 /tmp/headless-text.sh
hyprctl eval 'hl.exec_cmd("foot --title=HeadlessTest /tmp/headless-text.sh")'; sleep 2
hyprctl clients -j | jq -e 'any(.[]; .title=="HeadlessTest" and .mapped)'
grim -o WEBTOP-CPU /tmp/headless.png
magick identify /tmp/headless.png
magick /tmp/headless.png -format 'colors=%k\n' info:
if [[ ${1:-smoke} == serve ]]; then
    # Only publish on a host loopback port when running the container.
    # External Wayland capture is distinct from the built-in Pixman compositor.
    selkies --wayland --wayland-host-display="$WAYLAND_DISPLAY" --addr=0.0.0.0 --port=3000 --audio-enabled=false --gamepad-enabled=false --webcam-enabled=false
fi
