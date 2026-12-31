# Selkies 2.3.0 CPU SHM capture slot damage (experimental)

The pinned Selkies 2.3.0 source, commit `17d85ae9b882af28f238d512124eae129dd1697a`, always executes `frame.damage_buffer(0, 0, cw, ch)` inside `capture_loop_ext`, even though its two CPU buffers retain earlier captures. Our verified compositor trial cannot optimize copies when the client explicitly requires the entire buffer. This patch tracks the compositor's session damage events separately for each CPU slot. A slot can be used again only after its normal release; this does not change the existing allocation/release or encoder data ownership. New slots, capture aborts/failures, constraint/generation/cursor changes, unknown and invalid damage or excessive rectangle accumulation fall back to full damage. GPU and wlr paths keep their existing behavior. The experiment is off unless `PIXELFLUX_HOST_SHM_DAMAGE=1` is supplied.

```sh
git clone --branch 2.3.0 --depth 1 https://github.com/selkies-project/selkies.git selkies-2.3.0
cd selkies-2.3.0
test "$(git rev-parse HEAD)" = 17d85ae9b882af28f238d512124eae129dd1697a
# Run from the Webtop repo, passing the Selkies checkout path.
python3 /path/to/webtop-omarchy/experiments/selkies-slot-damage/apply.py "$PWD"
# The helper is dependency-free and can be tested separately with the pinned project's Rust toolchain.
rustc --edition=2024 --test crates/pixelflux/src/wayland/slot_damage.rs -o /tmp/webtop-slot-damage-test
/tmp/webtop-slot-damage-test
```

The patch script verifies the SHA-256 of the exact tagged `host.rs` (`48bced0720166825c6713ec9fe5b4452027887c03d6e65909b497283d2b5f3a2`) before applying. It was applied successfully to that source. This machine's current compiler image does not carry Rust or the required Selkies codec/build dependencies. The dependency-free helper was compiled and tested on the cloud with checksum-verified official Rust 1.89.0 (x86_64 Linux): **3 passed, 0 failed** (disjoint slot rotation, dropped-frame invalidation, malformed or bounded history). No toolchain was installed on the Mac. The actual client must be compiled using the pinned project's supported native build, including its codec and web assets, then verified in an isolated image with the compositor byte oracle, rotating-slot test, Chrome input/resize and matched CPU measurements. No binary substitution, no modified production executable, and no claim of end-to-end improvement yet.

## Reproducible native ARM64 build

The exact official prebuilt toolchain is published as `ghcr.io/selkies-project/selkies/bundle-toolchain:glibc-aarch64-15567cfac6f8b510` (ARM64 manifest `sha256:d866efb77bf38110eb7c54b9a58056dfd9e89ce488049e78d43bb653712bc7c4`, 1,101 MiB compressed). It carries upstream's static patched codecs and pinned Rust 1.99.1, avoiding a second set of unrelated codec builds. `build-in-toolchain.sh` mirrors the static-link part of the exact upstream bundle script, explicitly checks the toolchain and source key, and runs upstream's `server.sh`. It stages only the verified server executable, not a replacement for the user's entire runtime. All temporary linking changes are inside a disposable builder container and Cargo cache directories are persisted in the dedicated build work directory. Nothing touches the running desktop.

```sh
# From the Webtop repo; choose fresh disposable paths.
experiments/selkies-slot-damage/prepare-source.sh /tmp/selkies-arm64
# Build web assets using the pinned source's build-web.sh (upstream Node 26),
# or for this Webtop test use the exact existing version-matched 2.3.0 files.
mkdir -p /tmp/selkies-arm64/src/dist/web
id=$(docker create wo-standalone-readback:verify)
docker cp "$id:/usr/share/selkies/web/." /tmp/selkies-arm64/src/dist/web/
docker rm "$id"
# The Mac Docker VM has ~5 GiB RAM; use upstream's iterate profile first for functional testing.
SELKIES_CARGO_PROFILE=iterate CARGO_BUILD_JOBS=1 \
  experiments/selkies-slot-damage/build-arm64.sh /tmp/selkies-arm64/src /tmp/selkies-arm64/build /tmp/selkies-arm64/out
# Only if building succeeded:
docker build -f experiments/selkies-slot-damage/Dockerfile.trial -t wo-selkies-damage:verify /tmp/selkies-arm64/out
```

The official release uses fat LTO; the iterate profile is suitable for the constrained VM's first functional and same-binary A/B comparison, not a claim of equivalence to release profile speed. The source prep script, hashes, and shell syntax have been checked locally. The heavy ARM64 build itself must complete and pass runtime verification before promotion. For the matched comparison, use the same trial binary, quality and resolution, then include `compose.benchmark.yaml` in the disposable project and toggle only `PIXELFLUX_HOST_SHM_DAMAGE` from 0 to 1. Keep `WEBTOP_VERIFY_CAPTURE_DAMAGE=1` for the correctness proof (the benchmark override disables it only for timing).
