#!/bin/bash
# Run inside the disposable build stage, never on the host.
set -euo pipefail
jobs=${JOBS:-2}
opt=${RENDERER_OPT_LEVEL:-2}
case "$opt" in 0|1|2|3) ;; *) echo "Invalid renderer optimization level: $opt" >&2; exit 2;; esac
export PKG_CONFIG_PATH=/opt/sw/lib/pkgconfig CMAKE_PREFIX_PATH=/opt/sw
patches=https://raw.githubusercontent.com/BlackFireAlex/omarchy-android/0f4cee8336559f2bd54d805ccd44b68ff4d8658e/patches
fetch() {
    git init -q "$1"
    git -C "$1" fetch -q --depth=1 "https://github.com/$2.git" "$3"
    git -C "$1" checkout -q FETCH_HEAD
    test "$(git -C "$1" rev-parse HEAD)" = "$3"
}
apply_patch_file() {
    curl -fsSL --retry 3 "$patches/$1/$2" -o "$1.patch"
    echo "$3  $1.patch" | sha256sum -c -
    git -C "$1" apply "../$1.patch"
}

fetch aquamarine hyprwm/aquamarine a79fb21b2e2a82dd061a6d071802bcf38bd5c383
apply_patch_file aquamarine 0001-wayland-carry-proven-Android-KGSL-buffer-pipeline.patch 86ff2be2254760fde311d3adf0e0a416028922fe51b9004dd00e5ea93042196e
cmake -S aquamarine -B aq -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/opt/sw -DCMAKE_CXX_FLAGS_RELEASE="-O$opt -DNDEBUG"
ninja -C aq -j"$jobs" install

fetch hyprland hyprwm/Hyprland 5c9377c15f85c50648f35ca5a213754f95b93ca0
git -C hyprland submodule update --init --depth 1
apply_patch_file hyprland 0001-render-carry-proven-Android-KGSL-presentation-path.patch 7e295ff2fe4bbdb8c6d8823323d4383ef27e29c23b12209b499b7c86677cc582
fetch glaze stephenberry/glaze b518eec7a22e56ffa238b072c07f47efa7cea97f
# Bound build concurrency, not runtime compiler optimization.
sed -i "s/add_compile_options(-O3)/add_compile_options(-O$opt)/" hyprland/CMakeLists.txt
cmake -S hyprland -B hy -G Ninja -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_INSTALL_PREFIX=/opt/sw -DCMAKE_CXX_FLAGS_RELEASE="-O$opt -g0 -DNDEBUG" \
    -DFETCHCONTENT_SOURCE_DIR_GLAZE="$PWD/glaze" -DNO_HYPRPM=ON
ninja -C hy -j"$jobs" Hyprland hyprctl
bash /opt/export-renderer.sh
