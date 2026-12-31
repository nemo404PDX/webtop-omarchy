ARG BASE_IMAGE=wo-render-commit:trial
FROM ${BASE_IMAGE}
COPY standalone-start.sh /opt/webtop/standalone-start.sh
# Keep the standard Selkies session wrapper and services, but expose the
# independent Hyprland socket as the host display/capture target.
ENV SELKIES_WAYLAND_HOST_DISPLAY=wayland-2
RUN test "$(grep -c -- '--wayland-session="bash /defaults/startwm_wayland.sh"' /etc/s6-overlay/s6-rc.d/svc-selkies/run)" = 1 && \
    sed -i 's|--wayland-session="bash /defaults/startwm_wayland.sh"|--wayland-session="bash /opt/webtop/standalone-start.sh"|' /etc/s6-overlay/s6-rc.d/svc-selkies/run

# The upstream build left an empty root-owned cache directory in the image.
# Do not seed it into a fresh home volume; the desktop creates its own cache.
RUN if [ -d /config/.cache ]; then rmdir /config/.cache; fi
