# CPU renderer and standalone SHM allocator trial

**Experimental, opt-in only.** These images are separate from the default Webtop Omarchy image. No host kernel changes, fake DMA-BUF handles, GPU passthrough, or added container privileges are required. The prototype built upon the pinned Hyprland/Aquamarine and existing CPU-buffer experiment.

## Measure before replacing an allocator

The current nested Wayland allocator already uses reusable memfd/mmap-backed buffers and writes `glReadPixels` directly into the mapped slot. Aquamarine marks submitted slots locked until `wl_buffer.release`. The independent Vulkan linear-image experiment proves another way to draw into host memory, not an automatic speedup for this GLES compositor.

The GL interposer in `trace.c` records monotonic call durations and CPU time for `glFlush`, `glFinish` and `glReadPixels`, with dimensions, format and type. It does not capture pixels, window titles, input or user files. It is loaded only by the trial Hyprland process. The optional `WEBTOP_GL_PROFILE=1` setting in `benchmarks/browser-stream.mjs` selects a 15-second settling interval, 20-second idle interval, and reports timed GL calls within the same guest monotonic clock intervals as the activity measurements. The existing `HYPRLAND_SHM_GLFINISH=1` switch is useful only to split deferred rendering from readback: don't enable it as a default performance change.

At 1728×1046, 3 Mesa workers and tiled 40-lines/s Foot scroll on four guest vCPUs:

| Trial | Idle full-size readbacks | Active mean readback wall | Active mean `glFinish` wall | Active Hyprland CPU | Browser callbacks/s |
| --- | ---: | ---: | ---: | ---: | ---: |
| Baseline | 1,218 in 20.12 s | 7.317 ms | not called | 249.2% | 30.31 |
| Forced finish before readback | 1,220 in 20.13 s | 0.397 ms | 7.527 ms | 212.1% | 26.39 |

After the diagnostic barrier, the mean readback process CPU was 0.390 ms/call; without it, 20.721 ms/call included deferred rendering. The barrier changes scheduling and active throughput, so it is not an exact additive decomposition. It does establish that copying an already-rendered frame is inexpensive compared with completing software raster work. The default does around 60 full-size readbacks/s even on a static screen in this trial (7,229,952 bytes per frame, about 430 MB/s of nominal pixel traffic); idle Selkies averaged 43–46% of one core while Hyprland averaged 3–4%. The callbacks are not necessarily unique frames. Work on rendering and the idle capture pipeline is more promising than assuming a new allocator alone will fix performance.

The [capability probe](capabilities.c) also verifies the tested Mesa llvmpipe/lavapipe GLES/Vulkan device and driver UUIDs match, and GLES exposes `GL_EXT_memory_object_fd`. But the Vulkan host-allocation image is import-only and cannot be re-exported as opaque FD or DMA-BUF; opaque FD image allocations are export/import-capable, not interchangeable with a normal `wl_shm` fd. EGL provides DMA-BUF import but not export; neither GLES external semaphore support nor the Vulkan opaque-FD semaphore capability is available. Do not misrepresent the Vulkan host-pointer demonstration as a supported synchronized zero-copy GLES/Wayland transport.

## Correctness findings and experimental changes

- `SHMAge.hpp` and `apply-age.py`: a new or resized slot has age zero; on successful SHM acquisition, age is calculated from its actual last use (the original always returned pool length, even when skipping locked slots). Rollback restores the previous rotation position and conservatively invalidates age history. Unit tests cover first use, skipped locks, resize and rollback. Other allocator types retain original age behavior.
- `apply-monitor.py`: the original monitor commit accepted a matching DMA-BUF but not a matching SHM buffer. Even after GL rendered into a valid SHM slot, it could pick a different, unrendered slot and roll the swapchain back. Keep the exact rendered SHM slot if its format matches and it belongs to the current swapchain. **This is a concrete stale-frame risk**, not yet proof of the reported macOS app jitter's cause.
- `apply-headless.py`: opt-in `AQ_WEBTOP_HEADLESS_SHM=1` enables the existing CPU allocator on standalone headless outputs when no hardware allocator exists. The headless backend advertises only XRGB8888 and ARGB8888 when using that allocator. With `HYPRLAND_EGL_SURFACELESS=1`, Hyprland now creates an actual 1280×720@30 output and a native Foot terminal without a parent Wayland socket, then `grim` captures a valid 1280×720 PNG.
- The standalone browser test starts Selkies using its external Wayland capture option, not its built-in compositor as Hyprland's parent. Chrome decoded a 1280×712 stream with 8,610 red and 8,818 blue sampled pixels from a real terminal fixture. Selkies logs show external host capture and software Pixman/H.264. This is not a claim of end-to-end zero-copy, full Omarchy parity, lower CPU, or tested audio/input/clipboard/resize behavior.

![Actual Chrome decoded standalone headless test terminal](headless-browser.png)

The age-only trial streamed real video, but had much higher idle CPU; the SHM-unaware commit path could repeatedly reset age history by taking a peek and rolling back. Quickshell initially exited in that reused test volume (its logs warned Qt was built against 6.12.0 but installed Qt is 6.12.1), started after relaunch, and a concurrent compiler run makes the perf sample unsuitable for direct comparison. Both age and commit changes are required for further controlled testing. The combined commit-preserving trial passed `check.sh` on a fresh home and restored settled idle Hyprland to 4.3% of one core (age-only sample 151.8%, confounded as noted). The combined trial delivered 24.48 browser callbacks/s during active scroll, versus 30.31 in the baseline. It is not a performance win on that single sample. The corrected trial also passed the headless Chrome reconnect/resize sequence (1280×800 → close/reopen 1728×1084 → 1728×1046 → workspace switch), with matching background/bar/dock dimensions and zero large decoded-pixel changes in each settled static sample. The actual installed app jitter was not reproduced by the headless baseline either, so this is not proof it is fixed. Test the installed app and repeat throughput measurements before promotion.

## Reproduce the isolated experiments

From the source checkout with Docker running on ARM64. `webtop-omarchy-desktop:parity-ready` was the ABI-matched baseline. On a clean host, build the pinned `omarchy` target and tag it accordingly; avoid independently updating the rolling Arch packages between compiler and runtime. `wo-cpu-buffer-probe:latest` comes from [`../cpu-buffer/check.sh`](../cpu-buffer/check.sh).

```sh
docker build --target compiler -t wo-allocator-compiler:baseline .
docker build -t wo-render-profile:trial experiments/render-profile
docker build -f experiments/render-profile/Dockerfile.capabilities -t wo-allocator-capabilities:trial experiments/render-profile
docker run --rm --network none wo-allocator-capabilities:trial
docker build -f experiments/render-profile/Dockerfile.age --target build -t wo-allocator-compiler:age experiments/render-profile
docker build -f experiments/render-profile/Dockerfile.age -t wo-render-age:trial experiments/render-profile
docker build -f experiments/render-profile/Dockerfile.headless -t wo-render-headless:trial experiments/render-profile
docker build -f experiments/render-profile/Dockerfile.monitor -t wo-render-commit:trial experiments/render-profile
node experiments/render-profile/headless-browser.mjs
```

`Dockerfile.monitor` incrementally recompiles the pinned Hyprland renderer and uses the experimental Aquamarine library with its original ABI and appended private swapchain state. A production release should rebuild both together. This trial only exists as a separately tagged image; the source default is unchanged. The browser test starts a disposable container with a random loopback-only port and a fresh Chrome profile, runs a synthetic terminal, verifies its actual decoded red/blue pixels, and stops the container. It never mounts the production home or share, changes system TLS trust or publishes an image. `headless-session.sh` can also run in a disposable container with no network and without the `serve` argument for the standalone compositor/screencopy test.

For nested profiling, start an isolated Compose project with its own home and share, a different loopback port and test TLS files; use `compose.yaml` plus `compose.release.yaml`, override `WEBTOP_IMAGE=wo-render-profile:trial`, and run with `--no-build --pull never`. Use the benchmark only against a disposable `wo-*` project. The profiling image writes `/tmp/webtop-gl-profile.csv`. Run `node experiments/render-profile/reconnect.mjs wo-trial PORT` on that disposable session to repeat the static reconnect/resize/workspace test. See [performance benchmark instructions](../../docs/PERFORMANCE.md). Optional `WEBTOP_TEST_SPKI` is only for the exact generated trial server public-key hash; it does not disable browser certificate checks globally.

Next: verify installed-app reconnect against the corrected nested commit path, run a full native Omarchy shell on the standalone compositor, then compare identical resolution, encoder quality, input/clipboard/audio, idle and scrolling across both architectures. The new path is a working experimental backend, not a released replacement yet.
