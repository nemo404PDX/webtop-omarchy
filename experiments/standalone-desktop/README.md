# Standalone Omarchy CPU desktop (experimental)

This is a separate trial image, not the default Webtop desktop or a Docker Hub release. It builds on [the standalone allocator proof](../render-profile/README.md). It retains the normal S6/Selkies session lifecycle, D-Bus, PulseAudio, local Caddy HTTPS, shared-folder and user-home configuration. Hyprland is launched without a parent Wayland display and creates `WEBTOP-CPU` using the experimental SHM allocator. Selkies streams its external socket instead of nesting Hyprland beneath the built-in compositor. Selkies may still use internal Pixman surfaces and readback for external capture; this is not end-to-end zero-copy.

## What actually worked

- Normal desktop `check.sh` passed on `WEBTOP-CPU`: the genuine Omarchy shell, theme, dock, native titlebars, default MIME handlers, local apps, user paths and file share.
- Chrome's 1728×1046 viewport resized the actual Hyprland output to 1728×1046 at 30 Hz, not just a scaled video image. Selkies negotiated H.264 CRF 25 and the same stream resolution.
- With variable frame scheduling enabled, real Chrome pointer focus/keyboard input opened Foot with Option+Enter, typed and executed a synthetic `touch` command, displayed the completed command/prompt, opened Folio with F10, and switched workspaces with Ctrl+digit. The setup retains the normal PulseAudio service; the actual local socket and its output sink responded. Browser audio playback and macOS clipboard integration still require dedicated tests.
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
