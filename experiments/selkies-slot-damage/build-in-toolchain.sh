#!/bin/sh
# Execute ONLY inside the disposable official Selkies glibc ARM64 builder.
# Reuse the exact static-link setup from pinned infra/bundle/build-in-image.sh;
# build the server/shell via the upstream server.sh, but export only the server.
set -eu
[ "$(uname -m)" = aarch64 ]
REPO=/repo
BUILD=/build
OUT=/out
export SELKIES_BUILD_DIR="$BUILD"
export SELKIES_VERSION=2.3.0
export SELKIES_CARGO_PROFILE="${SELKIES_CARGO_PROFILE:-release}"
export CARGO_BUILD_JOBS="${CARGO_BUILD_JOBS:-2}"
export PATH="/opt/python/cp312-cp312/bin:${PATH}"
[ "$(cat "${SELKIES_TOOLCHAIN:?must use pinned builder}/key")" = 15567cfac6f8b510 ]
[ "$(sh "$REPO/infra/bundle/toolchain.sh" key)" = 15567cfac6f8b510 ]
[ -f "$REPO/dist/web/index.html" ]
TOOLCHAIN="$SELKIES_TOOLCHAIN"
. "$REPO/infra/packaging/xkbcommon.sh"
export SELKIES_CODECS="$TOOLCHAIN/codecs"
test -f "$SELKIES_CODECS/env.sh"
STATIC="$BUILD/static-link"
mkdir -p "$STATIC" "$OUT"
cp "$TOOLCHAIN/xservers/deps/lib/libgbm.a" "$TOOLCHAIN/xservers/deps/lib/libpixman-1.a" "$STATIC/"
cc -O2 -fPIC -Wall -Werror -c "$REPO/infra/bundle/pulse-loader.c" -o "$BUILD/pulse-loader.o"
ar rcs "$STATIC/libpulse.a" "$BUILD/pulse-loader.o"
export LIBRARY_PATH="$STATIC${LIBRARY_PATH:+:$LIBRARY_PATH}"
# This mirrors upstream within the throwaway builder, NOT the host/runtime.
rm -f /usr/lib64/libgbm.so /usr/lib64/libpixman-1.so /usr/lib64/libpulse.so \
      /usr/lib/libgbm.so /usr/lib/libpixman-1.so /usr/lib/libpulse.so
RUNTIME="$BUILD/static-runtime"
mkdir -p "$RUNTIME"
for archive in libstdc++.a libgcc_eh.a libgcc.a; do
  path=$(g++ -print-file-name="$archive")
  test -f "$path"
  ln -sf "$(readlink -f "$path")" "$RUNTIME/$archive"
done
printf 'INPUT(%s/libgcc_eh.a %s/libgcc.a)\n' "$RUNTIME" "$RUNTIME" > "$RUNTIME/libgcc_s.so"
export RUSTFLAGS="${RUSTFLAGS:+$RUSTFLAGS }-L native=$RUNTIME -C link-arg=-Wl,--enable-new-dtags -C link-arg=-Wl,-rpath,\$ORIGIN/../lib/selkies"
# The persistent output directory belongs to this exact pinned toolchain.
mkdir -p "$BUILD/target"
if [ -f "$BUILD/target/.toolchain-key" ]; then
  [ "$(cat "$BUILD/target/.toolchain-key")" = 15567cfac6f8b510 ]
else
  printf '%s\n' 15567cfac6f8b510 > "$BUILD/target/.toolchain-key"
fi
sh "$REPO/infra/packaging/server.sh" "$BUILD/server-root"
install -m755 "$BUILD/server-root/usr/bin/selkies" "$OUT/selkies"
"$OUT/selkies" --version | tee "$OUT/version.txt"
readelf -h "$OUT/selkies" | grep -F 'AArch64'
readelf -d "$OUT/selkies" | grep -E 'NEEDED|RUNPATH' | tee "$OUT/linkage.txt"
# Release keeps the upstream portable linkage contract. The iterate-only
# Webtop trial may use the installed Arch libudev/libinput SONAMEs; the trial
# image must verify all relocations before starting it. Do not package this
# binary as a standalone portable release.
allowed='lib(c|m|dl|pthread|rt)\.so\.[0-9]+|ld-linux[-a-z0-9_]*\.so\.[0-9]+'
if [ "$SELKIES_CARGO_PROFILE" = iterate ]; then allowed="$allowed|libudev\.so\.1|libinput\.so\.10"; fi
other=$(readelf -d "$OUT/selkies" | sed -n 's/.*(NEEDED).*\[\(.*\)\]/\1/p' | grep -vxE "$allowed" || true)
[ -z "$other" ] || { echo "Unexpected dynamic dependencies: $other" >&2; exit 1; }
(cd "$OUT" && sha256sum selkies > sha256.txt)
