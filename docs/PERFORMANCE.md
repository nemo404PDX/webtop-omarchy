# CPU rendering performance

Measured on Apple Silicon Docker Desktop, with four vCPUs and 4.8 GiB of VM RAM. The trial uses a fresh Chrome profile streaming the same 1728×1046 desktop, the same Tokyo Night theme, H.264 settings, and a controlled terminal scroll. The main desktop is left alone during tests. 100% CPU means one logical core, not 100% of the whole VM.

## Results (December 30, 2026)

| Renderer / workload | Container CPU | Hyprland CPU | Presented-video callbacks / second |
| --- | ---: | ---: | ---: |
| Previous unoptimized, 2 workers, tiled 20 lines/s | 171.6% | 156.4% | 20.2 |
| Optimized, 2 workers, tiled 20 lines/s | 170.5% | 155.7% | 20.2 |
| Optimized, 1 worker, tiled 20 lines/s | 101.6% | 90.8% | 13.0 |
| Optimized, 3 workers, tiled 20 lines/s | 258.1% | 238.5% | 29.4 |
| Optimized, 2 workers, tiled 40 lines/s | 173.1% | 156.6% | 20.1 |
| Optimized, 3 workers, tiled 40 lines/s | 261.4% | 239.2% | 29.2 |
| Optimized, 4 workers, tiled 40 lines/s | 270.0% | 247.7% | 30.0 |
| Optimized, 3 workers, 60 Hz target, tiled 40 lines/s | 262.8% | 240.9% | 29.8 |
| Final auto setting (3 workers), repeated tiled 40 lines/s | 277.4% | 257.0% | 28.3 |
| Optimized, 2 workers, damage-only readback, 850×500 floating | 163.1% | 139.9% | 30.3 |
| Optimized, 2 workers, normal readback, 850×500 floating | 150.3% | 127.2% | 30.2 |

The optimizing compiler solved the rolling-package ABI problem but did not materially reduce the measured scrolling CPU cost. Three workers get near the configured 30 Hz nested display target, increasing measured heavy-motion callback rate by about 40–45% versus two workers, at higher active CPU use. Four gave only a small additional gain. Raising the nested output target to 60 Hz did not materially improve the measured throughput; keep the existing 30 Hz target. One worker dropped responsiveness substantially. These are observational measurements, with the final auto setting repeated; the one-worker output reported 60 Hz while the other table runs except the explicit 60 Hz trial reported 30 Hz, and video callbacks can include duplicate frames. These numbers are not input latency measurements, absolute guarantees, or independent measurements of compiler optimization alone.

The early readback experiment did not improve this representative workload, so full-frame shared-memory readback remains the nested default. The separate standalone preview described below uses independently verified partial capture copies and other rendering optimizations. Partial compositor redraws remain the default; the existing Full redraws menu is a fallback for stale pixels. The optimized image also passed actual browser resize and streamed screenshot checks.

## Choose CPU worker count

```dotenv
WEBTOP_RENDER_THREADS=auto
```

Auto uses up to three software rendering workers, leaving one available CPU when possible. For a more resource-constrained host, use `WEBTOP_RENDER_THREADS=2`; use a higher number only if a measured workload benefits. Recreate the desktop after changing the setting.

```sh
sh performance.sh 10
node benchmarks/browser-stream.mjs wo-fresh 3443 normal tiled 20
node benchmarks/browser-stream.mjs wo-fresh 3443 heavy tiled 40
node benchmarks/browser-stream.mjs wo-fresh 3443 floating floating 20
```

The Node benchmark needs an already-running isolated trial, Chrome, Node.js 22+, and the project TLS root already trusted. It creates an isolated Chrome profile, opens a disposable terminal in workspace 9, and reports CPU and frame callback timing. Use the same viewport, theme, window mode and workload for comparisons; run trials sequentially with other workloads stopped.

## GPU path

`selkies gpu-probe` reported no GPU and `/dev/dri` was absent on the tested Mac Docker VM. The [Docker Desktop GPU passthrough documentation](https://docs.docker.com/desktop/features/gpu/) describes ordinary `--gpus` passthrough only for Windows WSL2 with a supported NVIDIA GPU. Native Linux Docker on suitable graphics hardware and Windows/WSL2 are separate acceleration candidates. Docker Model Runner's host Metal inference backend is not general graphics passthrough to an Arch Linux desktop. GPU acceleration is not required for the CPU baseline.

## Direct compositor experiment

Selkies exposes an external Wayland capture mode. On the tested Mac Docker VM, the patched Hyprland failed standalone startup with `CBackend::create() failed!` (no GPU/DRM device and no parent Wayland socket). An isolated Selkies process accepted the already-nested Hyprland socket and started its server with software Pixman, but that is **not** a replacement for a standalone compositor, and startup alone is not a frame throughput result. The nested path was retained at this stage. Subsequent experiments below implemented a working software headless allocator and standalone external-capture path; the normal source build remains nested.

With native capture, titlebars and LazyVim added, a repeat of the tiled 40-lines/s workload yielded 28.0 presented callbacks/s and 274.6% container CPU (254.4% Hyprland), at 1728×1046. The monitor reported 60 Hz; the build was finishing in the background, so treat it as a parity smoke measurement rather than a controlled comparison. It is consistent with the previous 28.3 callbacks/s automated three-worker repeat.

## Gamescope CPU-only experiment

[Gamescope](https://github.com/ValveSoftware/gamescope) is a Wayland microcompositor with XWayland support, designed to reduce copies and use Vulkan compute or direct DRM/KMS scanout where available. It also has a headless backend. It is not a drop-in replacement for the Hyprland-specific Omarchy shell.

A disposable container from the deployed image (no home/share mounts, no extra Docker capabilities) installed Arch ARM `gamescope 3.17.4-1`, `vulkan-swrast 1:26.3.3-1` and `vulkan-tools 1.4.370.0-1`. With `VK_DRIVER_FILES=/usr/share/vulkan/icd.d/lvp_icd.json`, Vulkan successfully enumerated `llvmpipe (LLVM 23.1.7, 128 bits)` as a CPU physical device. Running as the non-root container user in a private runtime directory:

```sh
gamescope --backend headless --expose-wayland -W 1280 -H 720 -r 30 -- sleep 5
```

Gamescope selected llvmpipe, reported no DRM format modifiers or `VK_EXT_physical_device_drm`, started its headless Wayland compositor and XWayland (software fallback), then reported `vkAllocateMemory failed (VkResult: -2)` and aborted at `MouseCursor::getTexture(): Assertion m_texture failed` (status 134). PipeWire capture also did not initialize in this minimal probe. The [3.17.4 renderer source](https://github.com/ValveSoftware/gamescope/blob/3.17.4/src/rendervulkan.cpp) marks flippable textures exportable and requests DMA-BUF memory; [the cursor path](https://github.com/ValveSoftware/gamescope/blob/3.17.4/src/steamcompmgr.cpp) requests a flippable texture. This is consistent with a software-buffer compatibility issue, not evidence that ordinary RAM was exhausted. No frames were benchmarked. A real CPU-only port would need a working software-buffer exchange/capture path, while preserving the Hyprland protocol expectations of Quickshell. Do not replace the working compositor or add Gamescope as a required dependency on the present evidence.

## Independent software buffer path

The [CPU buffer experiment](../experiments/cpu-buffer/README.md) verifies the common
alternative without committing to either compositor: software EGL, Vulkan
host-memory import, direct shader rendering into a memfd-backed image,
cross-process verification, software H.264 encoding, and a real double-buffered
Wayland stream displayed in Chrome through Selkies Pixman. The tested Mesa
driver reports DMA-BUF **import but not export** for these buffer/image usages;
the LinuxKit guest has no DRM device, udmabuf or DMA-BUF heap exporter. The
shared-memory path does not pretend a memfd is a DMA-BUF. No production
compositor or default build has been changed by this experiment.

## Isolating the current CPU bottleneck

Three subsequent tests used the same parity image, isolated `wo-filetest` instance, 1728×1046 Chrome stream, 30 Hz nested output, three Mesa workers and 40-lines/s tiled Foot workload. 100% CPU means one logical core. The tested server is Selkies 2.3.0. Each run used a fresh Chrome profile; idle sampling was ten seconds after switching to workspace 9, not a long-settled screen.

| Trial | Idle container CPU | Idle Selkies CPU | Scrolling container CPU | Scrolling Hyprland CPU | Scrolling callbacks/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Baseline | 58.3% | 53.4% | 250.0% | 228.7% | 28.28 |
| Explicit non-Turbo / paint-over defaults | 56.8% | 51.1% | 249.8% | 229.1% | 28.30 |
| Baseline with Hyprland logs enabled | 53.6% | 49.1% | 250.7% | 229.7% | 28.39 |

The explicit `SELKIES_VIDEO_STREAMING_MODE=false` and `SELKIES_USE_PAINT_OVER_QUALITY=true` environment test made no meaningful difference to this sample; the server's negotiated per-client setting was not independently verified. The active workload is dominated by Hyprland software rendering, not the encoder. In the short idle interval, Selkies was the main CPU user (49–53% of one core) and the browser reported about 60 presentation callbacks/s, which do **not** prove that every frame contains new pixels. The renderer binary contains the upstream `HYPRLAND_SHM_PROFILE` instrumentation; setting it and temporarily enabling Hyprland logging did not yield the per-readback timing lines in this trial. So process accounting does not yet isolate the cost of `glReadPixels` from software rasterization, and the independent shared-image proof is not a drop-in speedup claim. Longer settled-idle samples and actual per-frame timings are the next useful checks. No production defaults or running desktop were changed.

### Standalone Chrome relaunch / reconnect (December 30, 2026)

The installed Chrome app can reportedly show persistent jitter on opening; clicking a workspace clears it. A fresh headless Chrome client at 1280×800, closed and reopened at 1728×1084 then resized to 1728×1046, did not reproduce the sustained symptom. In each settled five-second sample, decoded video frame callbacks showed no large pixel changes on a static empty desktop, and the background, bar and dock dimensions matched the compositor output before a workspace change. This does not test the macOS application's actual window presentation or transient first frames; the reported defect remains open. Next compare the compositor geometry and an actual presented-frame recording **while** the installed app is flickering, before switching workspaces. Do not silently switch workspaces or assume the symptom is solved by a headless result.

## CPU allocator and direct compositor follow-up

The [render-profile experiments](../experiments/render-profile/README.md) now time the real GLES readback and wait stages. The baseline active `glReadPixels` averaged 7.317 ms wall time; after forcing a diagnostic `glFinish`, the already-rendered pixel readback took 0.397 ms and the finish took 7.527 ms. The diagnostic barrier lowered active callback throughput, so this is evidence of deferred software rendering cost, not a recommended default. Static idle still emitted around 60 full-frame readbacks/s.

Two experimental corrections address SHM swapchain age and the monitor commit's DMA-only validity check, which previously could select a different SHM slot than the rendered one. A fresh trial passed the normal desktop check and streamed; the corrected nested trial had 24.48 active callbacks/s, so we are not treating this as a speedup or shipping it by default.

With an opt-in SHM headless allocator, **standalone Hyprland now starts without a parent Wayland compositor or DRM device**, creates a headless display, renders a native terminal, and streams its actual colors to Chrome through Selkies' external capture mode. The tested browser stream was 1280×712 with software H.264; the standalone stack still needs full Omarchy parity, matching-quality performance comparisons, and reconnect/input/audio/clipboard verification. No production build, current user session or pending release image changed.

## Full standalone Omarchy trial

The [full standalone desktop experiment](../experiments/standalone-desktop/README.md) uses the normal session services and native Omarchy shell on `WEBTOP-CPU` captured externally by Selkies. Browser viewport changes applied to the actual output. Variable frame scheduling reduced settled idle CPU to about 2% of one core with no repeated frames in one 20-second sample; browser keyboard, terminal prompt, Folio and workspace changes passed. Active scrolling is still slower than the nested baseline. The standalone path and further capture optimizations remain opt-in experiments.

### Standalone partial capture experiment

A separate [damage-aware capture framebuffer trial](../experiments/standalone-desktop/README.md#damage-aware-capture-framebuffer-trial) accumulates actual mirror updates and keeps full client readback. 578/578 partial frames matched the full reference byte-for-byte. Matched 850×500 scrolling at 40 lines/s and 1728×1046, 30 Hz dropped active container CPU from 260.29% to 216.31% (16.9% reduction), at a comparable ~30 decoded browser callbacks/s. Corrected nested continuous rendering measured 205.10% active CPU and 57.07% short idle CPU for comparison. The new trial is not promoted; rapid reconnect retained the prior size and installed macOS PWA flicker is not verified fixed.

The next [partial SHM readback proof](../experiments/standalone-desktop/README.md#protocol-aware-partial-shm-readback-proof) copied 27,072/2,073,600 pixels across two reused age-two padded buffers, with both exact reference comparisons passing. Actual Selkies 2.3.0 declared full damage on every capture; the [opt-in client-side source patch](../experiments/selkies-slot-damage/README.md) was then built natively with the pinned toolchain and validated in Chrome.

The [native Selkies trial](../experiments/selkies-slot-damage/README.md#matched-native-client-measurements) passed 490/490 actual partial-copy comparisons and streamed input/window transitions. Matched native iterate binary A/B pairs reduced total GL readback pixel rate 110.3→68.4 million/s (~38%), but active container CPU changed 205.12→201.76% then 201.55→201.40% of one core. There is no material CPU/throughput gain established by those tests; rasterization and the remaining full output readback are the next focus. Neither production nor the Docker Hub candidate was replaced.

A [combined headless skip experiment](../experiments/standalone-desktop/README.md#combined-client-partial-copy-and-dedicated-headless-backing-slot-skip) passed 458/458 browser partial-copy comparisons and the independent tiled-color rotating-buffer fixture. With the same native client, eliminating the redundant full backing-slot copy reduced the floating workload's GL readback rate 68.35→13.27 million pixels/s and tiled 68.66→34.67 million/s; CPU and callback rates were essentially unchanged in both matched pairs. The next target is the final software draw into the unused virtual output slot, not another memory-transfer optimization. This is still experimental; installed Chrome app resize/jitter and production remain unchanged.

The [final headless draw experiment](../experiments/standalone-desktop/README.md#omit-the-unused-final-headless-output-draw) passed 436/436 browser partial-copy checks and all seven independent rotating-buffer color/stride checks. With identical stream settings, the floating workload used 194.73→185.70% of a core (4.6% less active CPU), while tiled used 277.43→280.28% with 17.72→20.30 callbacks/s (14.5% higher). Neither pair improved p95 callback gap materially; results are single pairs, not a general performance guarantee. The next target is measured scene render/raster cost. The default deployment remains unchanged.

The [scene raster profile](../experiments/standalone-desktop/README.md#scene-raster-profile) found a concrete render-state leak: capture sets `noSimplify=true`, with no reset before normal rendering. All 368 sampled active normal passes bypassed occlusion simplification solely because of that flag. Background and overlay surfaces accounted for 11.765 CPU-core seconds in the classified floating sample, more than the actual app surface's 2.256. This identifies a targeted fix rather than disabling themes or effects. The profiling timers are diagnostic, not throughput measurements.

The [normal-occlusion restoration trial](../experiments/standalone-desktop/README.md#restore-scene-occlusion-after-monitor-capture) fixes the confirmed state leak. Independent overlapping-layer reference hashes matched across four scenes and all 447 browser partial-copy checks passed. Same-binary timing showed 185.37→176.05% active CPU for floating scrolling, and 19.77→21.95 tiled callbacks/s at essentially unchanged CPU (278.92→277.18%). The tiled p95 gap fell 83.30→66.70 ms in this pair. No theme changes or production deployment.

The [one-shot headless output wake](../experiments/standalone-desktop/README.md#wake-the-idle-headless-output-on-configuration-changes) addresses the reproduced idle-resize stall: pending monitor configuration required a render pre-check, but VFR could sleep indefinitely. Two isolated Chrome test runs matched all four target sizes (initial/reopen under 0.66 s, live/rapid near 1.6 s). 428/428 partial pixel comparisons matched and the wallpaper at 1670×1046 settled. A 20.11-second idle sample had 2.68% container CPU, zero decoded callbacks and zero traced GL operations. Installed macOS PWA behavior remains unverified; live backend unchanged.

The [native macOS Chrome app-mode acceptance trial](../experiments/standalone-desktop/README.md#native-macos-chrome-app-mode-acceptance-trial) passed actual Retina/DPR-2 window resize, fullscreen, restore, same-profile reopen and wallpaper change with exact decoded/output geometry. A separate loopback preview is available for manual installed-PWA acceptance; production is unchanged.

A [daily-use candidate](../experiments/standalone-desktop/README.md#daily-use-candidate-without-per-frame-diagnostics) disables all five per-frame diagnostic files by default, not the rendering optimizations. Fresh resize checks and opt-in rotating-slot reference verification passed. Existing preview and live sessions remain unchanged.

### First picture after reopening (Dec. 30)

Repeated fresh Chrome profiles exposed a first-picture loss even after the
host's output geometry was correct. Audio and clipboard remained active; the
page had received encoded chunks, and a single keyframe request restored the
picture. Retain the measured native renderer rather than restart its capture
session. The browser makes at most three rate-limited keyframe requests
following initial settings, a decoder clear or video startup, only while
the picture is missing. There is no recurring steady-state timer.

The candidate passed eight browser resize/reconnect targets (all exact
dimensions, 590–1619 ms), four fresh-profile audio/clipboard/video passes,
two deliberate first-picture-loss tests (three and four dropped decoder
chunks respectively, each recovered after two keyframe requests), and the
full desktop parity checker. The actual Mac clipboard API permissions/manual copy still need a
human test. [Recorded test results](../experiments/render-profile/results/first-picture-recovery.json).

For the current integration status, exact local candidate, isolated verification
commands and remaining acceptance gates, see [Standalone renderer preview](PREVIEW.md).
The standard source build and older unpublished release candidate remain nested.
The performance results above are per-stage matched trials, not a claim that the
final image has been comprehensively benchmarked against the production image.
