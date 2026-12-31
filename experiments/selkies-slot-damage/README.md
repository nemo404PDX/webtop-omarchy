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
