# Test with the same Mesa/Arch userspace as the deployed CPU renderer, but no
# compositor, streaming service, host device passthrough, or persistent volume.
ARG BASE_IMAGE=webtop-omarchy-desktop:latest
FROM ${BASE_IMAGE}
RUN pacman -S --needed --noconfirm gcc vulkan-headers vulkan-swrast vulkan-tools glslang && pacman -Scc --noconfirm
WORKDIR /probe
COPY frame.h frame.c encoder.h encoder.c wayland_sink.h wayland_sink.c probe.c checker.vert checker.frag ./
RUN wayland-scanner client-header /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml xdg-shell-client.h && wayland-scanner private-code /usr/share/wayland-protocols/stable/xdg-shell/xdg-shell.xml xdg-shell-client.c
RUN glslangValidator -V checker.vert -o checker.vert.spv && glslangValidator -V checker.frag -o checker.frag.spv
RUN cc -Wall -Wextra -Werror -O2 frame.c encoder.c wayland_sink.c xdg-shell-client.c probe.c -o /usr/local/bin/cpu-buffer-probe -lvulkan -lEGL -lGLESv2 -lavcodec -lavutil -lswscale -lwayland-client
ENV HOME=/tmp LIBGL_ALWAYS_SOFTWARE=1 EGL_PLATFORM=surfaceless VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json
USER omarchy
ENTRYPOINT ["/usr/local/bin/cpu-buffer-probe"]
