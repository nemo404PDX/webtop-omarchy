FROM lscr.io/linuxserver/webtop:arch-i3@sha256:1fb302d4d02821927015b3d29a2bb1d58a64482b8075c8ddc4ccf49f06a8a4ae AS upstream

FROM upstream AS i3
COPY launch.sh i3.conf start.html /opt/webtop/
RUN sed -i 's|/usr/bin/i3 |/usr/bin/i3 -c /opt/webtop/i3.conf |' /defaults/startwm.sh && \
    grep -q /opt/webtop/i3.conf /defaults/startwm.sh && \
    i3 -C -c /opt/webtop/i3.conf

FROM upstream AS base
# Compiler and desktop share one Arch ARM package database and ABI snapshot.
ARG OMARCHY_ARCH_MIRROR=https://ca.us.mirror.archlinuxarm.org
RUN printf 'Server = %s/$arch/$repo\n' "$OMARCHY_ARCH_MIRROR" > /etc/pacman.d/mirrorlist && \
    pacman -Syyu --needed --noconfirm hyprland quickshell grim jq wl-clipboard && \
    pacman -Scc --noconfirm

FROM base AS compiler
RUN pacman -S --needed --noconfirm base-devel cmake ninja git hyprwayland-scanner wayland-protocols libdisplay-info libliftoff vulkan-headers
WORKDIR /tmp
COPY wayland/compile.sh wayland/export-renderer.sh /opt/
ARG JOBS=2
ARG RENDERER_OPT_LEVEL=2
RUN bash /opt/compile.sh

# Native titlebars v0.2.2 uses the Hyprland 0.56 API. Compile against
# the exact patched headers, not newer Arch package headers.
FROM compiler AS titlebars
RUN ninja -C hy -j2 start-hyprland && cmake --install hy && \
    mv /usr/include/hyprland /tmp/system-hyprland-headers && \
    git init -q /tmp/titlebars && \
    git -C /tmp/titlebars fetch -q --depth=1 https://github.com/omacom/omarchy-hyprland-titlebars.git 379ff910fcce9f0cc9b41f9a87c527997076a417 && \
    git -C /tmp/titlebars checkout -q FETCH_HEAD && \
    test "$(git -C /tmp/titlebars rev-parse HEAD)" = 379ff910fcce9f0cc9b41f9a87c527997076a417 && \
    PKG_CONFIG_PATH=/opt/sw/share/pkgconfig:/opt/sw/lib/pkgconfig cmake -S /tmp/titlebars -B /tmp/titlebars-build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr && \
    ninja -C /tmp/titlebars-build -j2 && \
    DESTDIR=/titlebars cmake --install /tmp/titlebars-build && \
    install -d /titlebars/usr/share/licenses/omarchy-hyprland-titlebars && \
    cp /tmp/titlebars/LICENSE /tmp/titlebars/LICENSE.MIT /titlebars/usr/share/licenses/omarchy-hyprland-titlebars/

FROM scratch AS binaries
COPY --from=compiler /renderer/ /

FROM base AS sway
ENV PIXELFLUX_WAYLAND=true WEBTOP_SESSION=sway
COPY launch.sh start.html /opt/webtop/
COPY wayland/shell.qml wayland/sway.conf wayland/hyprland.lua /opt/webtop/
COPY wayland/session.sh /defaults/startwm_wayland.sh

FROM sway AS hyprland
ENV WEBTOP_SESSION=hyprland SELKIES_ENABLE_CURSORS="false|locked"
COPY --from=compiler /renderer/ /opt/sw/

FROM base AS omarchy-source
ARG OMARCHY_VERSION=4.6.1
RUN git init -q /src && git -C /src fetch --depth=1 https://github.com/omacom/omarchy.git "refs/tags/v$OMARCHY_VERSION" && \
    test "$(git -C /src rev-parse FETCH_HEAD^{commit})" = 9cf54d3968224fa84cb3e8e8c326b62a0f6f4a6c && \
    git -C /src checkout -q FETCH_HEAD -- shell bin default config themes icons LICENSE version logo.svg && \
    printf '%s\n' "$OMARCHY_VERSION" >/src/version && rm -rf /src/.git

# Only extract architecture-independent images and their license.
FROM base AS stills
RUN curl -fsSL --retry 3 https://pkgs.omarchy.org/stable/x86_64/omarchy-themes-backgrounds-2026.12.01-1-any.pkg.tar.zst -o /tmp/stills && \
    echo "3e13538737a8f27b29a99a5c2c9144b24dced74118f5954d99c256115844ef21  /tmp/stills" | sha256sum -c - && \
    bsdtar -xf /tmp/stills -C / usr/share/omarchy/themes usr/share/licenses/omarchy-themes-backgrounds

FROM hyprland AS omarchy
# Do not refresh the package database independently of the renderer, or a
# rolling Arch library upgrade can invalidate the compiled binaries' ABI.
RUN pacman -S --needed --noconfirm \
      inotify-tools ttf-jetbrains-mono-nerd qt6-multimedia qt6-multimedia-ffmpeg qt6-imageformats imagemagick libqalculate ripgrep fd \
      xdg-desktop-portal xdg-desktop-portal-gtk gnome-themes-extra ffmpegthumbnailer kcolorscheme kconfig kiconthemes \
      xdg-user-dirs qt6-webengine papers webp-pixbuf-loader \
      layer-shell-qt hyprpicker tesseract tesseract-data-eng zbar wf-recorder lazygit \
      socat neovim tmux btop yazi thunar starship zoxide eza bat fzf bash-completion unzip slurp wtype libnotify inetutils fastfetch && \
    pacman -Scc --noconfirm
COPY --from=omarchy-source /src/ /opt/omarchy/
COPY --from=titlebars /titlebars/usr/ /usr/
COPY --from=stills /usr/share/omarchy/themes/ /usr/share/omarchy/themes/
COPY --from=stills /usr/share/licenses/omarchy-themes-backgrounds/ /usr/share/licenses/omarchy-themes-backgrounds/
ENV WEBTOP_SESSION=omarchy OMARCHY_PATH=/opt/omarchy SELKIES_WEB_ROOT=/usr/share/selkies/web
COPY overrides/ /opt/webtop/overrides/
RUN bash /opt/webtop/overrides/install-native-apps.sh && bash /opt/webtop/overrides/install.sh

# Keep third-party license notices with the published image.
COPY licenses/upstream/ /usr/share/licenses/webtop-omarchy-upstream/
