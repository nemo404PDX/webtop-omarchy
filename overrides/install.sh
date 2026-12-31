#!/bin/bash
set -eu
cd /opt/webtop/overrides
install -Dm644 fastfetch.jsonc /etc/fastfetch/config.jsonc
install -m755 bin/omarchy-version /opt/omarchy/bin/omarchy-version
install -m644 menu.json /opt/omarchy/default/omarchy/omarchy-menu.jsonc
# Keep the native grid free of legacy Webtop/Xfce duplicate launchers.
printf "\n" >> /opt/omarchy/default/omarchy/launcher.hides
cat launcher-webtop.hides >> /opt/omarchy/default/omarchy/launcher.hides
install -m644 shell.json /opt/omarchy/config/omarchy/shell.json
install -m644 /opt/omarchy/default/fonts/omarchy/omarchy.ttf /usr/share/fonts/omarchy.ttf
install -m644 fonts.conf /etc/fonts/conf.d/48-webtop.conf
# Chromium draws its own GTK titlebar. Hyprland handles window placement
# and Omarchy's dock minimize; expose only Close by default. Dconf user
# preferences override this schema default and are never rewritten here.
install -m644 webtop-decoration.gschema.override /usr/share/glib-2.0/schemas/zz-webtop-decoration.gschema.override
glib-compile-schemas --strict /usr/share/glib-2.0/schemas
test "$(GSETTINGS_BACKEND=memory gsettings get org.gnome.desktop.wm.preferences button-layout)" = "':close'"
# Only assign defaults for the installed native applications.
# User-level MIME settings can still override these system defaults.
install -d /etc/xdg
{ printf '[Default Applications]\n'; grep -E '=(folio|omaview|org\.gnome\.Papers|omawrite|omarchy-launch-editor)\.desktop$' /opt/omarchy/default/applications/mimeapps.list; } > /etc/xdg/mimeapps.list
install -Dm644 hyprland-portals.conf /usr/share/xdg-desktop-portal/hyprland-portals.conf
# Folio's D-Bus chooser uses the same working thumbnail renderer as Files.
sed -i 's|^Exec=/usr/bin/folio chooser$|Exec=/usr/local/bin/folio chooser|' /usr/share/dbus-1/services/org.freedesktop.impl.portal.desktop.folio.service
python /opt/webtop/overrides/patch-webtop-keyboard.py
python /opt/webtop/overrides/patch-webtop-resize.py
install -m644 profile.sh /etc/profile.d/webtop.sh
install -m755 bin/* /usr/local/bin/
ln -s /usr/bin/foot /usr/local/bin/xdg-terminal-exec
fc-cache -f
# Keep the tested Hyprland graphics path, replace only the desktop UI.
sed -i '/^exec .*Hyprland/i source /etc/profile.d/webtop.sh\nwebtop-init' /defaults/startwm_wayland.sh
sed -i 's|qs -p /opt/webtop/shell.qml|qs -p /opt/omarchy/shell/shell.qml|; /hl.exec_cmd("bash .*launch.sh")/d' /opt/webtop/hyprland.lua
cat desktop.lua >> /opt/webtop/hyprland.lua
# The upstream shortcut guide scans the user's usual Hyprland config path.
# Here the effective compositor config lives in the image.
sed -i 's|local config = os.getenv("HOME") .. "/.config/hypr/hyprland.lua"|local config = "/opt/webtop/hyprland.lua"|' /opt/omarchy/bin/omarchy-menu-keybindings
# The software scene graph has no shader mask support. Draw the actual preview.
sed -i 's/layer.enabled: maskShape.layer.enabled/layer.enabled: false/' /opt/omarchy/shell/plugins/image-picker/ImagePicker.qml
install -m755 bin/omarchy-theme-set /opt/omarchy/bin/omarchy-theme-set
install -m644 webtop-themes.desktop webtop-keys.desktop org.omarchy.about.desktop omarchy-browser.desktop omarchy-terminal.desktop omarchy-launch-editor.desktop /usr/share/applications/
update-desktop-database /usr/share/applications
# Pinta installs symbolic toolbar icons in this theme; refresh the cache.
gtk-update-icon-cache -f /usr/share/icons/hicolor
install -m755 bin/omarchy-launch-terminal /opt/omarchy/bin/omarchy-launch-terminal
# Align the browser's local welcome page with the new launch bindings.
sed -i '/<dl>/a <div><dt>Omarchy menu</dt><dd>Ctrl + Space</dd></div><div><dt>Apps / Themes</dt><dd>F3 / F4</dd></div>' /opt/webtop/start.html
bash /opt/webtop/overrides/terminal.sh
# Use the native screenshot entry point (Omasnap), not the older grim fallback.
# The Quake console is the real upstream layout; seed an ordinary terminal
# instead of opening a third-party agent installer in the container.
sed -i 's/omarchy-agent --pick/foot/' /opt/omarchy/default/hypr/qconsole.lua
# Quickshell invokes the background row provider by absolute path.
install -m755 bin/omarchy-theme-bg-* /opt/omarchy/bin/
bash /opt/webtop/overrides/identity.sh
