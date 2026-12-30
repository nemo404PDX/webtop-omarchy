#!/bin/sh
set -eu
cd "$(dirname "$0")"
IMAGE=${IMAGE:-wo-cpu-buffer-probe}
docker build --build-arg "BASE_IMAGE=${BASE_IMAGE:-webtop-omarchy-desktop:latest}" -t "$IMAGE" .
for mode in egl vk-copy vk-host vk-draw-copy vk-draw-host vk-host-image; do
    docker run --rm --network none -e LP_NUM_THREADS=3 "$IMAGE" "$mode" 1728 1046 120
done
# Odd dimensions exercise a padded linear image stride.
docker run --rm --network none -e LP_NUM_THREADS=3 "$IMAGE" vk-host-image 1731 1047 120
docker run --rm --network none -e LP_NUM_THREADS=3 --entrypoint bash "$IMAGE" -lc '
set -eu
cpu-buffer-probe vk-host-image 1728 1046 60 /tmp/cpu-probe.h264
count=$(ffprobe -v error -count_frames -select_streams v:0 -show_entries stream=nb_read_frames -of csv=p=0 /tmp/cpu-probe.h264)
test "$count" = 60
ffmpeg -v error -i /tmp/cpu-probe.h264 -f null -
echo "PASS: 60 H.264 frames decoded"
'
