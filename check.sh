#!/bin/sh
set -eu
endpoint=$(docker compose port caddy 443)
case "$endpoint" in
  127.0.0.1:*) ;;
  *) echo "Unexpected binding: $endpoint" >&2; exit 1 ;;
esac
curl --cacert .tls/root.pem -fSs --retry 5 --retry-connrefused --max-time 5 "https://$endpoint/" -o /dev/null
curl --cacert .tls/root.pem -fsS "https://localhost:${endpoint##*:}/" -o /dev/null
docker compose exec -T -u 1000 -e WEBTOP_EXPECT_OUTPUT_PREFIX="${WEBTOP_EXPECT_OUTPUT_PREFIX:-WAYLAND-}" -e WEBTOP_EXPECT_VFR="${WEBTOP_EXPECT_VFR:-false}" desktop bash -euo pipefail -c '
  export XDG_RUNTIME_DIR=/config/.XDG
  case "${WEBTOP_SESSION:-i3}" in
    hyprland|omarchy)
      export PATH="/opt/sw/bin:$PATH" LD_LIBRARY_PATH=/opt/sw/lib
      export HYPRLAND_INSTANCE_SIGNATURE=$(hyprctl instances -j | jq -er ".[0].instance")
      hyprctl monitors -j | jq -e --arg prefix "$WEBTOP_EXPECT_OUTPUT_PREFIX" ".[] | select(.name | startswith(\$prefix)) | [.name,.width,.height]"
      hyprctl configerrors -j | jq -e "all(.[]; length == 0)" >/dev/null
      if [[ $WEBTOP_EXPECT_VFR == true ]]; then
        hyprctl getoption debug:vfr -j | jq -e ".int == 1 or .bool == true" >/dev/null
      else
        hyprctl getoption debug:vfr -j | jq -e ".int == 0 or .bool == false" >/dev/null
      fi
      hyprctl getoption cursor:no_hardware_cursors -j | jq -e ".int == 1" >/dev/null
      if [[ $WEBTOP_SESSION == omarchy ]]; then
        test "$(whoami)" = omarchy
        test "$(hostname)" = omarchy
        test "$(id -g)" = 1000
        test "$HOME" = /config
        export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -r ".[0].wl_socket")
        source /etc/profile.d/webtop.sh
        test "$(omarchy-version)" = "$(cat /opt/omarchy/version)"
        fastfetch --config /etc/fastfetch/config.jsonc --logo none --pipe true | grep -F "Omarchy $(omarchy-version)"
        command -v omarchy-launch-about >/dev/null
        jq -e ".[\"desktop.about\"].action == \"omarchy-launch-about\"" /opt/omarchy/default/omarchy/omarchy-menu.jsonc >/dev/null
        grep -qx "Exec=omarchy-launch-about" /usr/share/applications/org.omarchy.about.desktop
        grep -qx "Icon=omarchy" /usr/share/applications/org.omarchy.about.desktop
        grep -qx "thunar" /opt/omarchy/default/omarchy/launcher.hides
        redraw=partial
        if [[ -e $HOME/.config/omarchy/webtop-full-redraw ]]; then redraw=full; fi
        test "$(webtop-render status)" = "$redraw"
        # Construct a dispatcher without changing the active workspace.
        test "$(hyprctl eval "assert(o.workspaces.focus(2, nil))")" = ok
        test "$(omarchy-shell shell ping)" = ok
        test "$(omarchy-shell notifications ping)" = ok
        hyprctl binds -j | jq -e "[.[] | select(.modmask == 0) | .key] | contains([\"F5\",\"F6\",\"F7\",\"F8\",\"F9\"])" >/dev/null
        test "$(hyprctl eval "assert(o.workspace_mode)")" = ok
        hyprctl binds -j | jq -e "[.[] | .description] | contains([\"Minimize window to the dock\",\"Toggle scratchpad\",\"Cycle workspace layout\",\"Toggle window grouping\"])" >/dev/null
        hyprctl layers | grep "namespace: omarchy-bar,"
        test -s "$HOME/.local/state/omarchy/current/theme/shell.toml"
        # Check the app-facing GTK settings on the actual desktop bus.
        export DBUS_SESSION_BUS_ADDRESS="unix:path=$XDG_RUNTIME_DIR/bus"
        mode=$(omarchy-theme-color --file "$HOME/.local/state/omarchy/current/theme/colors.toml" mode)
        gtk_theme=Adwaita
        if [[ $mode == dark ]]; then gtk_theme=Adwaita-dark; fi
        test "$(gsettings get org.gnome.desktop.interface color-scheme | tr -d "\047")" = "prefer-$mode"
        test "$(gsettings get org.gnome.desktop.interface gtk-theme | tr -d "\047")" = "$gtk_theme"
        test -s "$HOME/.local/state/omarchy/current/icons.revision"
        test -s "$HOME/.local/state/omarchy/current/theme/qtengine.colors"
        test -s "$HOME/.config/qtengine/config.json"
        test "$SELKIES_WEB_ROOT" = /usr/share/selkies/web
        curl -fsS http://127.0.0.1:3000/ | grep -F "selkies-core.js?v=webtop-alt-resize-1" >/dev/null
        served=$(curl -fsS "http://127.0.0.1:3000/selkies-core.js?v=webtop-alt-resize-1" | sha256sum | cut -d" " -f1)
        expected=$(sha256sum /usr/share/selkies/web/selkies-core.js | cut -d" " -f1)
        test "$served" = "$expected"
        test "$(xdg-mime query default inode/directory)" = folio.desktop
        test "$(xdg-mime query default image/png)" = omaview.desktop
        test "$(xdg-mime query default application/pdf)" = org.gnome.Papers.desktop
        test "$(xdg-mime query default text/markdown)" = omawrite.desktop
        test "$(xdg-mime query default text/plain)" = omarchy-launch-editor.desktop
        test -s "$HOME/.config/user-dirs.dirs"
        test -d "$(xdg-user-dir DOCUMENTS)"
        test -d "$(xdg-user-dir DOWNLOAD)"
        test -r /usr/lib/qt6/qml/QtQuick/Pdf/qmldir
        grep -Fqx "org.freedesktop.impl.portal.FileChooser=folio;gtk" /usr/share/xdg-desktop-portal/hyprland-portals.conf
        test -e /usr/lib/qt6/plugins/platformthemes/libqt6engine-plugin.so
        for app in nvim tmux btop yazi folio omaview papers plain omawrite omacalc pinta starship zoxide eza bat fzf grim slurp wtype wl-copy wl-paste notify-send omarchy-capture-screenshot omasnap hyprpicker tesseract wf-recorder lazygit zbarimg; do
          command -v "$app" >/dev/null
        done
        hyprctl plugin list -j | jq -e "any(.[]; .name == \"hyprbars\")" >/dev/null
        hyprctl binds -j | jq -e "any(.[]; .description == \"Toggle Quake console\")" >/dev/null
        test -s /etc/skel/.config/nvim/init.lua
        test -s /etc/skel/.local/share/nvim/lazy/lazy.nvim/lua/lazy/init.lua
        test -s "$HOME/.local/state/omarchy/current/background"
        for theme in /opt/omarchy/themes/*; do
          test -d "/usr/share/omarchy/themes/${theme##*/}/backgrounds"
        done
        omarchy-theme-bg-switcher --print-rows | grep -F "$(readlink "$HOME/.local/state/omarchy/current/background")" >/dev/null
        btop --version >/dev/null
        jq -e ".dock.visibility == \"first-app\" and .dock.pinned == [\"folio\",\"omarchy-browser\",\"omarchy-terminal\",\"omacalc\",\"omawrite\"]" /opt/omarchy/config/omarchy/shell.json >/dev/null
        for desktop_id in folio omarchy-browser omarchy-terminal omacalc omawrite; do
          test -r "/usr/share/applications/$desktop_id.desktop"
          test -s "$HOME/.local/share/icons/hicolor/scalable/apps/$desktop_id.svg"
        done
        test -s "$HOME/.config/starship.toml"
        mountpoint -q /shared
        test -r /shared
        test -w /shared
        test "$SELKIES_FILE_MANAGER_PATH" = /shared
        grep -q "^file:///shared" "$HOME/.config/gtk-3.0/bookmarks"
        omarchy-theme-current
      else
        hyprctl clients -j | jq -e ".[] | select(.mapped and (.class | test(\"chromium\"; \"i\"))) | .title"
      fi
      pgrep -x qs >/dev/null
      ;;
    sway)
      export SWAYSOCK="$XDG_RUNTIME_DIR/sway-ipc.$(id -u).$(pgrep -x sway).sock"
      swaymsg -t get_tree | jq -e ".. | objects | select(.app_id == \"chromium\") | .name"
      pgrep -x qs >/dev/null
      ;;
    i3)
      i3-msg -s "$XDG_RUNTIME_DIR/i3/ipc-socket.$(pgrep -x i3)" -t get_tree |
        tr "," "\\n" | grep -E "\"name\":\".*Chromium"
      ;;
    *) exit 1 ;;
  esac
'
