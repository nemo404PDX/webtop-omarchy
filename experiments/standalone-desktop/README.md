# Standalone Omarchy CPU desktop (experimental)

This is a separate trial image, not the default Webtop desktop or a Docker Hub release. It builds on [the standalone allocator proof](../render-profile/README.md). It retains the normal S6/Selkies session lifecycle, D-Bus, PulseAudio, local Caddy HTTPS, shared-folder and user-home configuration. Hyprland is launched without a parent Wayland display and creates `WEBTOP-CPU` using the experimental SHM allocator. Selkies streams its external socket instead of nesting Hyprland beneath the built-in compositor. Selkies may still use internal Pixman surfaces and readback for external capture; this is not end-to-end zero-copy.

## What actually worked

- Normal desktop `check.sh` passed on `WEBTOP-CPU`: the genuine Omarchy shell, theme, dock, native titlebars, default MIME handlers, local apps, user paths and file share.
- Chrome's 1728×1046 viewport resized the actual Hyprland output to 1728×1046 at 30 Hz, not just a scaled video image. Selkies negotiated H.264 CRF 25 and the same stream resolution.
- With variable frame scheduling enabled, real Chrome pointer focus/keyboard input opened Foot with Option+Enter, typed and executed a synthetic `touch` command, displayed the completed command/prompt, opened Folio with F10, and switched workspaces with Ctrl+digit. The setup retains the normal PulseAudio service; the actual local socket and its output sink responded. At that stage browser audio playback and macOS clipboard integration still required dedicated tests. The final integrated candidate passed browser audio decoding and synthetic bidirectional text clipboard checks; see the [preview guide](../../docs/PREVIEW.md) for the remaining physical host acceptance.
- Fresh container homes no longer inherit the empty, root-owned `/config/.cache` directory. The disposable input trial no longer emitted Starship permission errors. This is a trial image fix and does not modify existing user homes.

![Actual Chrome terminal input on the standalone desktop](browser-input.png)

## Measurements

All measurements use actual browser video at 1728×1046, 3 Mesa workers, 30 Hz monitor, and the same full screen quality settings and 40-lines/sec Foot scroll fixture. Continuous scheduling was the nested default for reliable final-keystroke visibility. The standalone path supports damage-driven VFR, verified with real input. CPU percentages are percentages of one logical CPU, not the entire four-vCPU VM. Browser callbacks can repeat an unchanged frame.

| Path | Settled idle container CPU | Active container CPU | Active browser callbacks/s |
| --- | ---: | ---: | ---: |
| Previous nested baseline | 50.24% | 270.16% | 30.31 |
| Corrected nested SHM buffer path | 65.94% | 213.04% | 24.48 |
| Standalone, continuous rendering | 223.80% | 255.75% | 9.39 |
| Standalone, variable frame scheduling | 2.29% | 253.53% | 16.32 |
| Standalone VFR, reuse capture framebuffer | 2.01% | 281.55% | 19.29 |
| Standalone VFR, reuse + skip unused output readback | 3.16% | 266.67% | 17.05 |

The standalone continuous path is considerably worse. VFR is the important idle change: from hundreds of GL readbacks to zero in a 20-second settled static sample (one later sample contained two readbacks and one callback). It stops unnecessary work without disabling video. Active motion remains slower than the nested baseline; the capture-framebuffer reuse result is one sample and higher CPU accompanies higher throughput. It is not an unqualified speedup. See [raw trials](results/) and the prior [renderer profile](../render-profile/results/).

External capture currently requests the compositor's mirror frame, draws it into another framebuffer and reads the result for the streaming encoder. Reusing that framebuffer removes repeated allocation without changing capture permission checks, no-screenshare redaction, cursor overlays, transformation, color conversion, or damage handling. The separate `Dockerfile.skip` tests whether a **dedicated headless virtual output** with a pending capture can skip the otherwise unused output-slot readback (the headless backend performs no scanout). This never skips the actual screenshare copy. It must not be generalized to a physical or nested output. In the dedicated trial the output readbacks fell from 477 to 244 in a roughly 12-second active sample; mean blocking readback wall time fell from 11.32 to 9.19 ms. Delivered callbacks nevertheless fell from 19.29 to 17.05 in these single runs. Browser input still passed; an empty-workspace wallpaper change reached the decoded Chrome image (2,256 out of 2,560 sampled pixels changed), and the subsequent static sample had zero video callbacks or ongoing flicker. An earlier check on a terminal-covered workspace was inconclusive; quick-reconnect had one sample with prior video dimensions, so reconnect timing remains open. This is not an established throughput improvement and is not enabled in the default standalone trial.

## Reproduce

First build the pinned renderer and standalone allocator trials described [here](../render-profile/README.md). Then from the repository root:

```sh
docker build -t wo-standalone-desktop:vfr experiments/standalone-desktop
docker build -f experiments/standalone-desktop/Dockerfile.capture --build-arg TRIAL_IMAGE=wo-standalone-desktop:vfr -t wo-standalone-cache:vfr .
docker build -f experiments/standalone-desktop/Dockerfile.skip -t wo-standalone-skip:vfr .
```

Use `compose.yaml` + `compose.release.yaml` with a separately named `wo-*` project, private share and home volume, local TLS and a different loopback port. Override `WEBTOP_IMAGE` to the tested local image, then `docker compose up -d --no-build --pull never`. Never run an experiment in the main desktop's Compose project. `WEBTOP_STANDALONE_VFR=0` in the trial service environment restores continuous scheduling for comparison; the nested baseline is unaffected. `WEBTOP_EXPECT_OUTPUT_PREFIX=WEBTOP-CPU WEBTOP_EXPECT_VFR=true sh check.sh` checks the actual expected backend. Use `WEBTOP_GL_PROFILE=1 node benchmarks/browser-stream.mjs wo-TRIAL PORT LABEL tiled 40`, `node experiments/standalone-desktop/browser-input.mjs wo-TRIAL PORT`, and `WEBTOP_TEST_WALLPAPER=1 node experiments/render-profile/reconnect.mjs wo-TRIAL PORT` to exercise the actual browser. The latter is a headless Chrome reconnect/wallpaper test, not a physical macOS installed-PWA test. `WEBTOP_TEST_SPKI` can pin only the fresh trial TLS public key if its root is not in the Mac trust store. Use `docker compose down` only with the corresponding named trial project to stop it.

The inherited Quickshell package has logged a Qt 6.12.0 versus 6.12.1 build/runtime mismatch. Some trial starts exited before the normal checker could pass; a trial-only relaunch after portal startup worked. Rebuilding with coherent Qt package versions is a separate reproducibility issue before promoting the new image.

The user reported wallpaper-change flicker on the existing installed Chrome app. A read-only live geometry check showed 1670×1046 for the monitor, background and bar/dock widths; eight direct Hyprland screencopy samples had an identical aggregate top-bar color. The flicker stopped around that check, but requesting a screencopy can cause a redraw, so neither the trigger nor the cause is established. No production compositor settings were changed.

The corrected nested trial also passed a wallpaper-only test at the reported 1670×1046 viewport using Everforest: 1,717 of 2,560 sampled wallpaper pixels changed, followed by 291 stable decoded callbacks with matching layer geometry and no large pixel changes before a workspace switch. This is evidence for the candidate, not verification of the installed macOS PWA itself.

## Damage-aware capture framebuffer trial

`Dockerfile.damage` adds a separate opt-in experiment atop the cached capture framebuffer. It accumulates the actual mirror writes across output commits, rather than assuming the last frame's damage is sufficient. With a normal-transform full-output SHM capture, separate cursor, explicitly allowed capture, no redaction rules or permission snapshot, and an already initialized same-size/format framebuffer, only the union of changed pixels is redrawn in that framebuffer. First frame, mode changes, missing mirror updates, cursor overlays, capture restrictions and unsupported paths retain the full render. All client buffers are still read back in full; this intentionally does **not** change the protocol damage events or assume the client's buffers are consecutive. No change is made to production.

Selkies actually negotiated `ext-image-copy-capture-v1` with a consumer-side cursor. With `WEBTOP_VERIFY_CAPTURE_DAMAGE=1`, every eligible partial render was compared byte-for-byte against a fresh full render into the same client buffer. The full render replaces the result even if it differs, and the proof logs only counts and equality, never pixel content or hashes. In the disposable Chrome scroll/input/geometry trials, **578 of 578** completed partial frames matched. Median changed-region coverage was **23.81%** of the 1728×1046 frame (range 2.75–99.45%). Real browser input and native Folio worked; a floating terminal moved visibly in the decoded browser (1,409 of 3,072 downsampled pixels changed), then entered/exited fullscreen (2,249 changed on each transition). An initial movement fixture moved the compositor window but was not visually distinguishable against overlapping terminal windows; the empty-workspace retest passed. A wallpaper selection changed 2,172 of 2,560 sample pixels; the settled sample had no callbacks. The reconnect test retained the previous 1728×1046 geometry on the initial two requested sizes; it is **not** evidence that rapid resize/reconnect, or the installed macOS app pin, is fixed. See [verification results](results/damage-verification.json) and [reconnect samples](results/damage-reconnect.jsonl).

Reproduce (using the same isolated Compose setup above):

```sh
docker build -f experiments/standalone-desktop/Dockerfile.damage -t wo-standalone-damage:verify .
WEBTOP_TEST_WINDOW_GEOMETRY=1 node experiments/standalone-desktop/browser-input.mjs wo-TRIAL PORT
```

`WEBTOP_CAPTURE_DAMAGE=0` disables partial redraw. `WEBTOP_VERIFY_CAPTURE_DAMAGE=0` disables the additional full-render reference pass **only in the disposable benchmark**; the image defaults to checking every partial frame. The eventual next optimization is protocol-aware partial client readback, including the difference between client-buffer age and session-frame damage. It will require proving disjoint changes with rotating client slots and full fallback on new buffers, not just shortening a copy.

For matched timing, add `experiments/standalone-desktop/compose.damage-benchmark.yaml` to the trial's Compose files, start with `WEBTOP_CAPTURE_DAMAGE=0`, run the 850×500 floating workload at 40 lines/sec (`node benchmarks/browser-stream.mjs wo-TRIAL PORT damage-ab-0 floating 40`), stop the trial, recreate it with `WEBTOP_CAPTURE_DAMAGE=1`, and repeat. Keep the same image, home, display geometry, worker count and stream settings. The short A/B run uses the same 10-second pre-work idle and 12-second active samples, without frame-by-frame comparison overhead. The timing trial produced 424 partial captures, 12 full captures, median 23.81% of frame; its diagnostic writes remain included in the measured cost.

| Matched floating workload | Short idle CPU | Active container CPU | Hyprland CPU | Active browser callbacks/s | p95 callback gap |
| --- | ---: | ---: | ---: | ---: | ---: |
| Standalone cached full redraw | 20.33% | 260.29% | 236.2% | 29.87 | 50.10 ms |
| Standalone cached partial redraw | 20.49% | 216.31% | 190.6% | 30.38 | 49.97 ms |
| Corrected nested compositor (continuous) | 57.07% | 205.10% | 177.1% | 37.91 | 49.93 ms |

The single matched run saved **16.9% of active container CPU** and **19.3% of Hyprland CPU** with comparable decoded callback rate/gap. These percentages are relative to the baseline, not absolute machine utilization. Both short idle measurements include startup/connection work (unlike the settled 20-second idle tests above); the absence of idle browser callbacks does not imply zero CPU. Callback counts include repeated frames. The corrected nested comparison consumed 205.10% active CPU at the same 1728×1046, 30 Hz output, and 40-line/sec workload; thus standalone partial redraw is about 5.5% higher active CPU in this specific test but has lower idle CPU. Nested continuous callbacks also include repeated frames and cannot be interpreted as 38 distinct rendered frames per second. The improvement is demonstrated for a smaller active region, not fullscreen scrolling, and remains a separate experimental image. Repeat runs and the client-readback work are still needed before promotion.

## Protocol-aware partial SHM readback (proof)

`Dockerfile.readback` extends the damage capture trial for `ext-image-copy-capture-v1` only. The damage event is relative to the session's last successful frame, but the attached buffer may be several frames old. The server accumulates damage for each known buffer (weak identity, bounded to 16 entries). It unions that buffer's pending damage, the client's declared invalid region, and the current frame's changed region; unknown or evicted slots and unsupported/failed/renegotiated paths fall back to full copy. The damage event is sent on successful copy before ready. The `WEBTOP_STRIDED_READBACK=1` proof path uses a single GLES3 `GL_PACK_ROW_LENGTH` rectangle read for validated packed 32-bit SHM buffers, preserving the existing buffer-size/row bounds checks and restoring the prior row length. Other formats retain their original copy path. Full-frame byte verification remains opt-in and the trial defaults to it.

The independent `Dockerfile.slots` fixture painted disjoint left/right 140×90 overlay tiles, used three capture buffers with 64 bytes of padding per row, and captured fresh and two-frame-old slots. All seven captures had both expected exact colors and unchanged padding; the two warmed old slots required 27,072 pixels of a 2,073,600-pixel frame (1.31%, or 98.69% fewer pixels copied). Both partial copies matched a fresh full render byte-for-byte. The first two old-slot copies conservatively fell back to full while the history warmed. See [client fixture](results/readback-slots.txt) and [server counts](results/readback-slots-server.txt). This is not a throughput benchmark.

Real Chrome streaming with Selkies 2.3.0 also proved 403 exact full-reference comparisons on reused two-frame-old buffers and zero mismatches. But **every actual Selkies buffer request declared full damage**, including known age-two slots, so no partial readbacks occurred; the full-copy benchmark with the reference oracle enabled is not a performance result. The cause is the [pinned client code](https://github.com/selkies-project/selkies/blob/17d85ae9b882af28f238d512124eae129dd1697a/crates/pixelflux/src/wayland/host.rs#L4133). An opt-in [source patch for the client](../selkies-slot-damage/README.md) addresses that side. The subsequent native ARM64 client build and actual Chrome proof are documented there; use its matched measurements rather than claiming gains from the synthetic fixture alone.

Reproduce in a disposable project (never the running desktop):

```sh
docker build -f experiments/standalone-desktop/Dockerfile.readback -t wo-standalone-readback:verify .
docker build -f experiments/standalone-desktop/Dockerfile.slots -t wo-readback-slots:verify .
# Start the latter image using the isolated Compose procedure above, no browser connected.
docker compose -p wo-TRIAL exec -T -u1000 desktop bash -lc 'source /etc/profile.d/webtop.sh; export XDG_RUNTIME_DIR=/config/.XDG; export WAYLAND_DISPLAY=$(hyprctl instances -j | jq -er ".[0].wl_socket"); webtop-readback-slots'
```

`WEBTOP_PARTIAL_READBACK=0` preserves the prior full copy/reporting path. The prototype, fixture and client patch are all opt-in; production remains unchanged.

## Combined client partial copy and dedicated-headless backing-slot skip

`Dockerfile.combined` uses the exact native Selkies 2.3.0 test binary from the [previous matched client experiment](../selkies-slot-damage/README.md), combines the verified capture damage and per-slot readback path with the prior dedicated-headless skip patch, and enables the full-frame comparison oracle by default. The skip is limited to a normal render of a real Aquamarine headless SHM output with a pending output capture; physical or nested output buffers still use their normal readback. It does not skip mirror rendering or the actual client capture copy. Only the compositor binary changes from the previous client trial.

Actual Chrome under the combined image passed **458/458** partial-frame comparisons, keyboard/terminal/Folio/workspace input and floating movement (1,393 sampled pixels changed), fullscreen/restore (1,987/1,980), wallpaper selection (2,231 of 2,560 sampled pixels changed) and a stable settled wallpaper sample. The independent seven-frame Wayland fixture also passed both expected exact colors, fresh and age-two older slots and unchanged row padding; two warmed partial copies of 27,072 pixels matched full references. Those tile colors independently test the captured content, not just equality with the same mirror. Headless same-geometry reopen/wallpaper passed, not the installed macOS PWA or difficult rapid-resize case. [Proof counts](results/combined-proof-counts.json), [synthetic actual color fixture](results/combined-slots.txt), [browser input](results/combined-input.txt), [wallpaper samples](results/combined-wallpaper.jsonl).

```sh
# After building the patched native Selkies trial image:
docker build -f experiments/standalone-desktop/Dockerfile.combined -t wo-selkies-combined:verify .
docker build -f experiments/standalone-desktop/Dockerfile.slots --build-arg TRIAL_IMAGE=wo-selkies-combined:verify -t wo-combined-slots:verify .
```

For matched timing in a disposable `wo-*` project, include `compose.combined-benchmark.yaml` and toggle `WEBTOP_SKIP_UNUSED_HEADLESS_READBACK=0`/`1`. Both runs retain the partial-copy client and strided readback, and turn off the extra full-frame oracle for timing only. The same compositor and server executable, viewport, workload and stream quality must be used.

| Workload | Headless output skip | Active CPU | Idle CPU | Browser callbacks/s | Total GL pixels read/s |
| --- | --- | ---: | ---: | ---: | ---: |
| Floating 850×500 | Off | 203.49% | 4.84% | 30.77 | 68.35 million |
| Floating 850×500 | On | 204.42% | 4.81% | 30.61 | 13.27 million |
| Tiled 1708×1000 | Off | 293.09% | 4.64% | 19.00 | 68.66 million |
| Tiled 1708×1000 | On | 293.88% | 5.47% | 19.38 | 34.67 million |

Both use the actual 1728×1046, 30 Hz output, 40 lines/s scroll, three renderer workers, H.264 x264 CRF 25 (Peak 4000), PaintOver CRF 18, and no reference-oracle overhead. The floating pair ran off then on; the tiled pair ran on then off. The GL trace confirms the full unused output-slot copy was eliminated: floating 370 full-size calls → 1 (the actual capture fallback), total readback rate fell about **80.6%**; tiled rate fell **49.5%**. The CPU difference is negligible in both pairs (+0.46%/+0.27% relative to baseline), and callback rates are comparable. Tiled p95 callback gap was 83.24→66.70 ms in the single pair, not a confirmed smoothness win. Bulk memory transfer is no longer this workload's limiting factor. `OpenGL::end()` still composites the final framebuffer into an unused headless output slot *before* the skip, in addition to maintaining the screenshare mirror. The next targeted experiment is to omit that redundant final **software draw** only after a successful mirror update and only on a dedicated headless output, retaining the full fallback, synchronization, and all capture transforms/redaction. Do not skip actual rasterization, capture, physical, or nested output work. Production remains unchanged. Raw [floating off](results/combined-ab-0.json), [floating on](results/combined-ab-1.json), [tiled off](results/combined-tiled-0.json), [tiled on](results/combined-tiled-1.json).

## Omit the unused final headless output draw

`Dockerfile.blit` adds `WEBTOP_SKIP_UNUSED_HEADLESS_BLIT=1` to the combined native Selkies and headless readback experiment. The normal rendering pass and separate capture mirror remain intact. Only a normal-render, independent headless SHM output with a pending monitor capture, no real output mirrors, and a successful mirror refresh may omit the final staging texture draw. The subsequent output buffer submission, binding, synchronization and lifetime handling remain unchanged. If the mirror is not refreshed, both the final draw and backing readback follow their original paths. Physical and nested outputs, fake capture renders and capture permissions are not changed. The switch is gated on the previous readback skip, not on desktop theme or viewport dimensions.

The local ARM64 build succeeded. The trace recorded 490 eligible successful mirror refreshes with the final draw omitted. All 436 browser partial client copies matched the full-render oracle exactly, with no mismatches. Real Chrome keyboard and pointer input, native Folio, floating window movement, fullscreen/restore and workspace switching passed; a wallpaper change affected 2,227 of 2,560 decoded sample pixels, then settled with no callbacks. A separate seven-frame independent color/rotating SHM-buffer test passed with exact color and row padding checks, including both age-two partial copies (27,072 of 2,073,600 pixels each). See the [raw verification and timing files](results/). These tests are not proof of rapid reconnect/resize or installed macOS PWA behavior.

Matched timing uses the same compiled trial binary with the output readback skip enabled in both cases, and toggles only the last draw. The display is 1728×1046 at 30 Hz, 3 Mesa workers, real Chrome decoded H.264 CRF 25 (Peak 4000), PaintOver CRF 18, 40 lines/sec; the reference oracle is off during measurement. Percent CPU is relative to one core, and video callbacks are not necessarily distinct frames.

| Workload | Final draw | Active CPU | Active callbacks/s | p95 gap |
| --- | --- | ---: | ---: | ---: |
| Floating, 850×500 | Normal | 194.73% | 28.97 | 66.63 ms |
| Floating, 850×500 | Omitted | 185.70% | 29.72 | 66.63 ms |
| Tiled | Normal | 277.43% | 17.72 | 83.33 ms |
| Tiled | Omitted | 280.28% | 20.30 | 83.30 ms |

These single matched pairs suggest 4.6% lower floating-workload CPU and about 14.5% more tiled callbacks per second at roughly the same CPU (+1.0%). No meaningful improvement in p95 callback gap was observed. This is a promising but modest result, rather than a verified general CPU reduction. Repeat measurements before promotion; the production desktop and release image are unchanged.

Reproduce:

```sh
docker build -f experiments/standalone-desktop/Dockerfile.blit -t wo-selkies-blit:verify .
docker build -f experiments/standalone-desktop/Dockerfile.slots --build-arg TRIAL_IMAGE=wo-selkies-blit:verify -t wo-blit-slots:verify .
```

Use the disposable Compose setup above. For a correctness run set `WEBTOP_TRACE_HEADLESS_BLIT=1` and retain the default oracle; for timing add `compose.blit-benchmark.yaml` with `WEBTOP_SKIP_UNUSED_HEADLESS_BLIT=0` and then `1`. Run the same floating and tiled benchmarks with the same settings. The next useful target is the actual scene rendering cost: profile the pass and software raster work before making another graphics-path change.

## Scene raster profile

`Dockerfile.scene` builds a diagnostic version of the final-draw trial. `WEBTOP_SCENE_TIMING=stage` brackets normal render passes and mirror draws with GLES completion barriers; `element` brackets individual scene elements and classifies surfaces by window/layer role (never names, titles or contents). Elapsed process CPU includes Mesa worker threads. These barriers deliberately alter execution scheduling, so the figures describe timed work and are **not** an optimization benchmark. Direct work before the capture render pass is not accounted for by `capture_scene`. Damage area in element logs is the pass's supplied damage, not necessarily the pixels actually shaded. `state` records the normal simplification bypass reasons without adding synchronization barriers.

All samples use disposable real Chrome sessions, the same 1728×1046 at 30 Hz, 3 Mesa workers and H.264 CRF 25 stream. Stage-mode floating scrolling consumed 15.807 CPU-core seconds in the normal pass versus 1.729 in mirror refresh over 12 seconds; tiled scrolling was 19.340 versus 4.207. In the first element-mode runs, surface draws represented 87.7% (floating) and 84.1% (tiled) of instrumented element CPU; blur was not active and shadows/decorations were comparatively small. Subsequent classified runs separated the dominant surfaces:

| Timed element | Floating CPU-core seconds | Tiled CPU-core seconds |
| --- | ---: | ---: |
| Background layer (wallpaper) | 8.760 | 6.064 |
| Overlay layer | 3.005 | 2.053 |
| App window main surface | 2.256 | 6.015 |
| Clear | 1.030 | 2.758 |
| Floating titlebar | 0.832 | — |
| Top layer surfaces | 0.004 | 1.258 |

A source review exposed a specific cause: the pinned Hyprland revision `5c9377c15f85c50648f35ca5a213754f95b93ca0` sets `m_renderData.noSimplify = true` in `CScreenshareFrame::renderMonitor()`, and `CRenderPass::render()` then bypasses occlusion simplification. The renderer initializes the flag false but no normal-render reset was found. The independent state-only trial recorded 15 normal passes with simplification allowed at initialization, then 451 with the state bypass enabled. **All 368 normal passes within the active scrolling sample bypassed simplification because of the leaked flag, not because of an element that legitimately requests bypass.** This is consistent with the background/overlay repeatedly receiving the window's entire damage region. The next candidate is resetting only this capture-specific state at the appropriate render boundary while preserving the capture bypass and legitimate blur/transformation exceptions. It needs independent full-scene reference comparisons as well as the existing capture oracle. No production change has been made.

Reproduce with `docker build -f experiments/standalone-desktop/Dockerfile.scene -t wo-selkies-scene:profile .`, the disposable Compose setup and `compose.scene-profile.yaml`. Set `WEBTOP_SCENE_TIMING=stage`, `element`, or `state`; sample with `WEBTOP_SCENE_PROFILE=1 node benchmarks/browser-stream.mjs wo-TRIAL PORT LABEL floating 40` (repeat tiled). For stage/element aggregate samples also set `WEBTOP_GL_PROFILE=1` for the longer settled idle/GL sample. Earlier unclassified element results used the same timer before surface-role classification was added; classified results are reproducible with the current source. Raw results are in [results](results/).

## Restore scene occlusion after monitor capture

`Dockerfile.occlusion` restores only the capture-specific `noSimplify` flag to false at the beginning of **normal** rendering. Monitor capture still sets the flag for its own pass, and legitimate element-driven no-simplification decisions remain unchanged. This fixes the persistent state leak identified above without disabling transparency, wallpaper, blur, shadows or other theme settings.

Independent `Dockerfile.occlusion-fixture` tests captured four synthetic overlapping-layer scenes with the flag off and on: opaque overlap, a transparent hole plus a translucent stripe, lower-layer update, moving the overlay, and removing it. In each scene all 12,600 synthetic-region pixels were checked (including 1,400 translucent pixels in each of the first two scenes, validated against the reference synthetic hash), and every capture preserved padded SHM row bytes. All four region hashes were identical between the original and corrected paths. The baseline fixture observed 7 normal passes stuck in the state bypass; the corrected fixture observed 23 normal passes with simplification allowed and no state bypass. This verifies scene output independently of the capture-only partial-copy oracle.

Real browser proof: 447/447 partial-copy byte comparisons matched; 563/563 sampled normal passes allowed simplification, with no state bypass. Real keyboard and pointer input, Folio, moving a floating window, fullscreen/restore, workspace switching and wallpaper update passed. Wallpaper changed 2,223 of 2,560 decoded sample pixels; settled sample had zero callbacks. The tests do not establish actual installed macOS PWA reconnect/resize behavior or all compositor effects.

Matched same-binary A/B timing uses 1728×1046 at 30 Hz, 3 Mesa workers, H.264 CRF 25 (Peak 4000), PaintOver CRF 18, 40-line/sec scrolling, no full-reference comparisons or timing barriers. State counters are enabled on both sides. CPU percentages refer to one core; callbacks may include repeated frames.

| Workload | State restoration | Active CPU | Active callbacks/s | p95 gap |
| --- | --- | ---: | ---: | ---: |
| Floating, 850×500 | Off | 185.37% | 30.11 | 66.60 ms |
| Floating, 850×500 | On | 176.05% | 30.28 | 66.57 ms |
| Tiled, 1708×1000 | Off | 278.92% | 19.77 | 83.30 ms |
| Tiled, 1708×1000 | On | 277.18% | 21.95 | 66.70 ms |

The floating workload used 5.0% less active CPU at the same decoded callback rate. The tiled workload delivered 11.0% more callbacks/s at essentially unchanged CPU, with p95 gap about 16.6 ms lower. These are single matched samples, not universal throughput guarantees. State logging verified that all active ordinary passes in the off runs bypassed simplification, while the on runs allowed simplification. The production backend and Docker Hub release are unchanged.

Reproduce:

```sh
docker build -f experiments/standalone-desktop/Dockerfile.occlusion -t wo-selkies-occlusion:verify .
docker build -f experiments/standalone-desktop/Dockerfile.occlusion-fixture -t wo-occlusion-fixture:verify .
```

Use a disposable trial project, `WEBTOP_RESTORE_OCCLUSION=0` or `1`, and `WEBTOP_SCENE_TIMING=state`. With the fixture image and no browser capture client, run `webtop-occlusion-scene` as the desktop user on its actual Wayland socket, as for the rotating-buffer fixture above. Compare the synthetic-only output across both flag settings. For browser performance add `compose.occlusion-benchmark.yaml` and run `WEBTOP_SCENE_PROFILE=1 node benchmarks/browser-stream.mjs wo-TRIAL PORT LABEL floating 40` (repeat tiled); correctness uses the default capture oracle instead. Raw measurements and fixture outputs are in [results](results/).

## Wake the idle headless output on configuration changes

The stricter [resize negotiation probe](../render-profile/resize-negotiation.mjs) checks the actual browser viewport, compositor output and first decoded frame of the requested dimensions, not merely that some video appears. It reopens with the same fresh browser profile, then resizes live and issues a rapid three-size burst. With the occlusion candidate, all four automatic targets timed out after 12 seconds even though the browser computed the intended dimensions and the server logged the resize requests. A manual resolution request eventually reached 1728×1046 in 5.65 seconds, but returning to Auto and rapidly resizing stalled again. The old sink was resized visually even while the actual output remained at the previous size.

The pinned Hyprland output-management protocol enqueues pending configuration-success events and schedules monitor-rule reload. The monitor-rule manager consumes its reload flag in `render.preChecks`; with VFR and no desktop damage, a normal render may never occur until user interaction. Selkies waits up to five seconds for the output-management response and can instead follow the old host mode. This explains the observed stalling and is consistent with the reported workspace-switch workaround.

`Dockerfile.resize` applies a narrow one-shot wake on a successful output-management apply request, after the pending success event is queued, for the enabled **WEBTOP-CPU** headless output only. It uses the existing monitor frame scheduler, not a forced refresh loop, and retains the normal reload, mode application and protocol acknowledgement. Physical and nested outputs are unchanged.

| Stage | Requested | Previous candidate | One-shot wake, run 1 | One-shot wake, run 2 |
| --- | --- | --- | ---: | ---: |
| Initial connect | 1280×800 | Timed out | 0.644 s | 0.657 s |
| Same-profile reopen | 1728×1084 | Timed out | 0.591 s | 0.589 s |
| Live resize | 1728×1046 | Timed out | 1.639 s | 1.610 s |
| Rapid resize burst | 1670×1046 | Timed out | 1.579 s | 1.588 s |

Both runs matched CSS viewport, monitor, decoded video and first target frame. The second run retained the full-reference pixel oracle; subsequent browser scrolling/input/fullscreen/wallpaper proof yielded 428/428 partial-copy matches and zero mismatches. The wallpaper change at the reported 1670×1046 viewport reached 2,243 of 2,560 sampled pixels, then settled with zero callbacks and matching monitor/bar/background/dock sizes. A separate settled 20.11-second idle sample recorded **2.68% of one CPU core**, zero decoded callbacks and zero traced GL operations. This retains damage-driven idle behavior. Browser tests use ordinary headless Chrome with synthetic viewports, not the installed macOS Chrome app; that real app remains the next user-visible acceptance check.

Reproduce with `docker build -f experiments/standalone-desktop/Dockerfile.resize -t wo-selkies-resize:verify .` and the isolated Compose procedure. Use `WEBTOP_WAKE_HEADLESS_ON_OUTPUT_CONFIG=0` to compare with the prior behavior. Run `node experiments/render-profile/resize-negotiation.mjs wo-TRIAL PORT` and inspect each `target` record; the diagnostic can try the normal manual resolution control if automatic sizing fails. Raw probe, server logs and verification are under [render-profile/results](../render-profile/results/). Production remains untouched.

## Native macOS Chrome app-mode acceptance trial

Use `native-app-window.mjs` from [render-profile](../render-profile/native-app-window.mjs) against an isolated `wo-*` project. It launches a real, visible Chrome app-mode window on macOS with a temporary browser profile, uses actual native window bounds (not headless emulation), waits for viewport, compositor, and decoded video geometry to agree, and retests after closing/reopening the browser. It does **not** install into or change the user's existing Chrome profile or pinned PWA.

On the MacBook Pro at DPR 2, the preview passed all five geometry checks: initial 1050×632, native resize 1330×762, fullscreen 1728×1028, restored 1330×762, reopen 1180×692. In every case a matching decoded frame was observed. The wallpaper selection visibly changed 2,238 of 2,560 sampled pixels. Initial launch briefly negotiated physical 2100×1264 before converging on the configured CSS dimensions; subsequent changes settled in roughly 2.6–2.8 seconds including the test's stable-window wait, including the one-second debounce. Raw observations are in [native-app-window.jsonl](../render-profile/results/native-app-window.jsonl). This test exercises a real native window with Retina scale, but manual verification of the separately installed PWA pin is still needed for that exact entry point.

For user acceptance, the isolated preview is published only to loopback at 127.0.0.1:3543 with its own home volume and shared-folder directory, the same local TLS identity, a distinct preview manifest, diagnostics/oracle disabled, and the verified `wo-selkies-resize:verify` image. The main desktop remains on 127.0.0.1:3001 with its original home, image, and settings. Stop only the named preview when finished; do not delete the main home volume.

## Daily-use candidate without per-frame diagnostics

`Dockerfile.daily` packages the resize candidate with the same renderer and capture optimizations, but gates the per-frame capture diagnostic files and GL interposer. It defaults GL trace, capture trace, full-reference pixel oracle, blit trace and scene profiling off. Benchmarks remain reproducible on the earlier experimental images, or explicitly opt in with `WEBTOP_TRACE_GL=1`, `WEBTOP_TRACE_CAPTURE=1`, or the reference oracle setting. This avoids accumulating diagnostic files and spending CPU on measurement during normal use.

A separate fresh daily candidate passed all four actual Chrome viewport/monitor/decoded-size checks in 0.639–1.675 seconds. After the resize/redraw fixture all five diagnostic files were absent. Re-enabling the full-reference oracle in the independent rotating-slot fixture passed all seven colors/padded-stride checks, with both age-two partial copies (27,072 of 2,073,600 pixels) matched to the full reference. Browser audio and Mac clipboard acceptance were separate at this stage; see the later [first-picture and audio/clipboard tests](../selkies-slot-damage/README.md#same-size-reconnect-and-audioclipboard). The already-running preview and main desktop were not restarted or changed.

```sh
docker build -f experiments/standalone-desktop/Dockerfile.daily -t wo-selkies-daily:verify .
```

### Reconcile the current UI layer before promotion

The exploratory renderer images inherited the Omarchy parity base from before the later welcome-page, Chromium decoration and license-notice commits. The daily image now copies the **current** source-controlled start page (including all four external links with new-tab behavior), preserves the Omarchy shortcut rows, installs the same close-only GTK schema default used by the normal Dockerfile, and includes the upstream license notices. It does not replace user's dconf overrides or rerun installation hooks.

A fresh integrated image passed the repository's full `check.sh` with standalone expectations (`WEBTOP_EXPECT_OUTPUT_PREFIX=WEBTOP-CPU WEBTOP_EXPECT_VFR=true`), including native Folio/Omaview, MIME handlers, theme assets, dock, keyboard shortcuts, titlebar plugin, native apps and shared directory. The start page, GTK default and three license files were checked independently. The running separate preview received those same UI files without a session restart; the original backend was untouched. Use the integrated daily build for any subsequent promotion, after user acceptance and preservation of the original home/rollback image.

```sh
docker build -f experiments/standalone-desktop/Dockerfile.daily -t wo-selkies-daily:integrated .
```
