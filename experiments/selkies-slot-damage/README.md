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

The patch script verifies the SHA-256 of the exact tagged `host.rs` (`48bced0720166825c6713ec9fe5b4452027887c03d6e65909b497283d2b5f3a2`) before applying. It was applied successfully to that source. The original compositor compiler image does not carry Rust or Selkies codec/build dependencies. The dependency-free helper was compiled and tested on the cloud with checksum-verified official Rust 1.89.0 (x86_64 Linux): **3 passed, 0 failed** (disjoint slot rotation, dropped-frame invalidation, malformed or bounded history). No toolchain was installed on the Mac. The native ARM64 client build below uses the pinned project's toolchain, codecs and version-matched web assets. The existing production executable is unchanged.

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

The official release uses fat LTO; the iterate profile is suitable for the constrained VM's first functional and same-binary A/B comparison, not a claim of equivalence to release profile speed. The source prep and the native ARM64 iterate build completed locally (12m07s Cargo compilation). The initial portable linkage check rejected `libudev.so.1` and `libinput.so.10`; the constrained iterate build links these two known SONAMEs dynamically, unlike the original portable release. Both resolve in the exact pinned Arch runtime and `ldd -r` found no missing libraries or undefined symbols; `--version` and `--help` succeeded. The trial image enforces this relocation check. Only the iterate trial permits these two SONAMEs; the portable release check remains strict. The native executable embeds 2,038 version-matched web files and reports Selkies, pixelflux and pcmflux 2.3.0 with the expected software codecs. For the matched comparison, use the same trial binary, quality and resolution, then include `compose.benchmark.yaml` in the disposable project and toggle only `PIXELFLUX_HOST_SHM_DAMAGE` from 0 to 1. Keep `WEBTOP_VERIFY_CAPTURE_DAMAGE=1` for the correctness proof (the benchmark override disables it only for timing).

## Native browser correctness proof

Actual streamed Chrome video at 1728×1046 and the 850×500 floating terminal workload produced 392 completed partial-copy comparisons during the first benchmark. Across all browser scroll, input, window geometry and reconnection fixtures, **490/490** partial-copy frames matched the full-frame reference exactly. All partial copies used age-two slots; the median copied area was 430,416 / 1,807,488 pixels (23.81% of the frame). The GL trace shows actual 854×504 rectangular readbacks rather than per-row calls. Actual browser keyboard opened Foot and Folio, entered the shell command, switched workspace, moved a floating window (1,394 sampled pixels changed) and entered/restored fullscreen (1,962 / 1,948 changed). Wallpaper selection changed 2,234 of 2,560 sampled pixels; the settled sample had no repeated callbacks. The rapid reconnect/resize test again retained the previous dimensions on two samples and observed transient major frame changes; this is not evidence that the installed macOS Chrome app jitter or resize behavior is fixed. [Exact proof counts](results/proof-counts.json), [browser input](results/input-geometry.txt) and [reconnect samples](results/reconnect.jsonl).

## Matched native client measurements

Two matched A/B pairs (second in reverse order) use the same rebuilt iterate-profile server, the same 1728×1046 output at 30 Hz, the 850×500 floating Foot workload at 40 lines/s, three renderer workers, and identical H.264 CRF 25 (Peak 4000), PaintOver CRF 18. The full-frame oracle is off only for timing. CPU percentages refer to one logical CPU, and video callbacks can repeat a frame. GL pixel rate counts both the output-slot readback and the capture readback, not just bytes delivered to the encoder.

| Run | Client partial damage | Active CPU | Settled idle CPU | Video callbacks/s | GL pixels read/s |
| --- | --- | ---: | ---: | ---: | ---: |
| A/B 0 | Off | 205.12% | 4.94% | 30.77 | 110.33 million |
| A/B 1 | On | 201.76% | 4.84% | 30.81 | 68.40 million |
| Reverse 1 | On | 201.40% | 5.52% | 30.72 | 68.39 million |
| Reverse 0 | Off | 201.55% | 4.96% | 30.76 | 110.29 million |

The readback optimization is **working**, cutting aggregate GL pixel transfers by approximately **38%** in both pairs; a typical capture rectangle alone is 23.81% of a full frame. Active CPU only improved 1.64% in the first pair and 0.07% in the reverse pair; video rate and p95 gap (50 ms) were essentially unchanged. Thus no material end-to-end CPU speedup is established. GL readback still has to wait for software rasterization, and there is still a full output-slot readback on each active frame. The next targeted experiment is to combine the dedicated headless output's independently tested unused-output-readback skip with partial capture and profile the resulting rendering pipeline, without skipping physical or nested scanout. Keep this as an experiment until repeated correctness and performance tests support promotion. The production desktop was not restarted or changed; installed Chrome app flicker is not verified fixed. Raw [A/B off](results/ab-0.json), [A/B on](results/ab-1.json), [reverse off](results/repeat-0.json), [reverse on](results/repeat-1.json).

### Same-size reconnect and audio/clipboard
The integrated daily image decoded a 997 Hz synthetic Linux PulseAudio tone in
Chrome's playback worklet (measured peak 996 Hz at 48 kHz). Text round-tripped
through the browser's clipboard UI/message path and real Linux Wayland
clipboard. The proof uses a temporary Chrome profile and an in-memory browser
clipboard, not the physical host clipboard; browser permission prompts and
manual host copy/paste still need a user check.

`experiments/render-profile/audio-clipboard.mjs` runs this check against an
explicit throwaway `wo-audio-clip` stack on a dedicated port >=3544, with a
test TLS SPKI hash. It mutes Chrome output while measuring decoded audio.

An unchanged-size reopen occasionally returned a 1280×800 monitor with
no decoded video frame even while audio and clipboard worked. Reopening the
native ext capture session did not eliminate it; a stalled page had already
received three video chunks and one explicit keyframe request restored the
picture without input or workspace switching. The startup settings can clear
the decoder after those initial chunks on a static desktop. The retained fix
is **browser-only**: after initial settings, decoder reset or startup
acknowledgement, ask for a keyframe if no picture has appeared, at most three
times (750/1750/3250 ms), and cancel by generation, socket, output, hidden or
stopped state. There is no continuous polling. The original validated native
renderer is retained unchanged.

`apply-first-frame.py --web` checks the pinned shipped JS hash before patching;
`--source` applies equivalent TypeScript changes before an upstream web build.
The daily Dockerfile includes the patch, and `Dockerfile.first-frame` can layer
it onto the exact pre-patch integrated image for a fast isolated rebuild.
The test can deliberately discard decoder input for the first 500 ms with
`WEBTOP_DROP_FIRST_VIDEO=1`. Four fresh-profile audio/clipboard/video runs
passed with the final patch. Two fault-injected runs dropped three and four
chunks respectively and both recovered the visible picture after two bounded
keyframe requests. See [recorded results](../render-profile/results/first-picture-recovery.json)
and the [preview guide](../../docs/PREVIEW.md).
