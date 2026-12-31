ARG COMPILER_IMAGE=wo-allocator-compiler:baseline
ARG BASE_IMAGE=webtop-omarchy-desktop:parity-ready
FROM ${COMPILER_IMAGE} AS build
COPY trace.c /tmp/webtop-gl-profile.c
RUN cc -std=c11 -O2 -Wall -Wextra -Werror -fPIC -shared /tmp/webtop-gl-profile.c -ldl -o /tmp/webtop-gl-profile.so
FROM ${BASE_IMAGE}
COPY --from=build /tmp/webtop-gl-profile.so /opt/webtop/gl-profile.so
# Apply only in the disposable profiling image. Retain the original renderer.
RUN test "$(grep -c '^exec /opt/sw/bin/Hyprland' /defaults/startwm_wayland.sh)" = 1 && \
    sed -i 's|^exec /opt/sw/bin/Hyprland|exec env LD_PRELOAD=/opt/webtop/gl-profile.so WEBTOP_GL_PROFILE_FILE=/tmp/webtop-gl-profile.csv /opt/sw/bin/Hyprland|' /defaults/startwm_wayland.sh
