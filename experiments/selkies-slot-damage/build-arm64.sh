#!/bin/bash
# Native ARM64 build with the exact content-addressed upstream toolchain.
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
source_dir=${1:?usage: build-arm64.sh PATCHED_SOURCE BUILD_WORK OUTPUT}
build_dir=${2:?missing build work directory}
out_dir=${3:?missing output directory}
source_dir=$(cd "$source_dir" && pwd)
mkdir -p "$build_dir" "$out_dir" "$build_dir/cargo-registry" "$build_dir/cargo-git"
build_dir=$(cd "$build_dir" && pwd)
out_dir=$(cd "$out_dir" && pwd)
test -f "$source_dir/dist/web/index.html" || { echo 'Run pinned scripts/ci/build-web.sh or provide the existing version-matched web assets first.' >&2; exit 2; }
image=ghcr.io/selkies-project/selkies/bundle-toolchain@sha256:d866efb77bf38110eb7c54b9a58056dfd9e89ce488049e78d43bb653712bc7c4
# 1.1 GiB compressed on first pull. No production project/container is mounted.
docker run --rm --platform linux/arm64 \
  -v "$source_dir:/repo:ro" -v "$build_dir:/build" -v "$out_dir:/out" \
  -v "$here/build-in-toolchain.sh:/webtop-build.sh:ro" \
  -v "$build_dir/cargo-registry:/opt/rust/cargo/registry" -v "$build_dir/cargo-git:/opt/rust/cargo/git" \
  -e SELKIES_CARGO_PROFILE="${SELKIES_CARGO_PROFILE:-release}" \
  -e CARGO_BUILD_JOBS="${CARGO_BUILD_JOBS:-2}" \
  -e CARGO_PROFILE_ITERATE_CODEGEN_UNITS="${CARGO_PROFILE_ITERATE_CODEGEN_UNITS:-32}" \
  "$image" sh /webtop-build.sh
