FROM lscr.io/linuxserver/webtop:arch-i3@sha256:1fb302d4d02821927015b3d29a2bb1d58a64482b8075c8ddc4ccf49f06a8a4ae
COPY launch.sh i3.conf start.html /opt/webtop/
RUN sed -i 's|/usr/bin/i3 |/usr/bin/i3 -c /opt/webtop/i3.conf |' /defaults/startwm.sh && \
    grep -q /opt/webtop/i3.conf /defaults/startwm.sh && \
    i3 -C -c /opt/webtop/i3.conf
