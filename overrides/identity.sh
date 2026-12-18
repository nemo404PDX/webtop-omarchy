#!/bin/bash
# Rename LinuxServer's existing account before s6 maps it to PUID/PGID.
set -eu
usermod -l omarchy abc
groupmod -n omarchy abc
sed -i 's/^abc /omarchy /' /etc/sudoers.d/abc
mv /etc/sudoers.d/{abc,omarchy}
visudo -cf /etc/sudoers.d/omarchy
for dir in /etc/crontabs /defaults/crontabs; do
  if [[ -f $dir/abc ]]; then mv "$dir/abc" "$dir/omarchy"; fi
done
# Keep the separate HTTP basic auth default unchanged.
for service in init-adduser init-crontab-config init-device-perms init-selkies-config init-video svc-cron svc-selkies svc-xsettingsd; do
  sed -i '/SELKIES_BASIC_AUTH_USER/!s/\<abc\>/omarchy/g' "/etc/s6-overlay/s6-rc.d/$service/run"
done
grep -q 's6-setuidgid omarchy' /etc/s6-overlay/s6-rc.d/svc-selkies/run
test "$(getent passwd omarchy | cut -d: -f6)" = /config
