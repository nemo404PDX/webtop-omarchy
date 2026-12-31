# Standalone CPU renderer preview

**Development status, December 31, 2026:** locally verified candidate, not the
default Webtop backend or a published Docker Hub image. The ordinary
[quick start](../README.md#quick-start) and earlier
[0.1.0 ARM64 candidate](releases/0.1.0-arm64.md) still use nested rendering.

## What changed

| Existing nested backend | Standalone CPU candidate |
| --- | --- |
| Hyprland runs beneath Selkies' compositor | Hyprland owns a virtual `WEBTOP-CPU` output; Selkies captures its external Wayland socket |
| Continuous frame scheduling | Damage-driven variable frame scheduling |
| Full client capture readback | Cached capture framebuffer, per-slot damage and partial SHM copies |
| Nested layer-layout resize correction | One-shot output-configuration wake and bounded browser keyframe recovery |

The standalone allocator uses shared memory and software EGL. This is not
GPU acceleration, DMA-BUF export, or an end-to-end zero-copy pipeline.
The capture path preserves normal output/capture semantics, skips unused
backing-slot readback and drawing only for the dedicated headless output,
and restores normal scene occlusion after the capture-specific pass.
Per-frame diagnostic logging and reference comparisons are off for daily use;
they can be enabled for controlled tests.

The candidate includes the current Omarchy welcome-page repository link and
new-tab behavior, native shortcuts and app defaults, close-only Chromium GTK
default (without overwriting explicit preferences), and upstream license
notices. The normal home-volume and dedicated host-share layout is unchanged.

## Verified results

| Check | Result |
| --- | --- |
| Native Retina Chrome app-mode, preceding renderer | Five matching decoded/output geometry checks: open, resize, fullscreen, restore, reopen; wallpaper changed |
| Final browser candidate | 8/8 matching geometry targets (including four same-size reopens), 590–1,619 ms |
| Fresh browser profiles | 4/4 video, decoded audio and bidirectional text clipboard checks |
| Deliberate initial-picture loss | 2/2 recovered; three and four dropped chunks, respectively, two keyframe requests each |
| Fresh desktop parity | Full `check.sh` passed with standalone output and VFR expectations |
| Settled idle, preceding one-shot-wake renderer | 2.68% of one CPU core over 20.11 seconds, zero decoded callbacks and traced GL operations |

These are observations, not general frame-rate guarantees. Active scrolling
remains a CPU-heavy workload. The audio test generated a 997 Hz tone (decoded
peak 996 Hz) with Chrome output muted. The clipboard test used an in-memory
browser API shim and real Linux Wayland clipboard; it did not read or overwrite
the physical Mac clipboard.

The initial-picture failure occurred even when output dimensions were correct:
startup settings could clear the browser decoder after its first input, leaving
an idle desktop without a new frame. The final browser patch requests a
keyframe only while the first picture is missing, up to three scheduled
requests (750/1750/3250 ms); it cancels when no longer applicable. No recurring
steady-state refresh loop or native capture restart is required.

Raw evidence: [native Chrome window observations](../experiments/render-profile/results/native-app-window.jsonl),
[first-picture results](../experiments/render-profile/results/first-picture-recovery.json),
[performance comparisons](PERFORMANCE.md) and [desktop parity](PARITY.md).

## Try the local candidate separately

The verified local image was tagged `wo-selkies-daily:first-frame3` (image ID
`sha256:1643f11c17bdd366caf18a598a96e82d4ebbf795133cf41e05484d7958973935`).
This tag is local only; it cannot be pulled from Docker Hub. Its source includes
the browser startup fix in commit `6217acf`. A separate earlier developer
preview may still be running an older image; do not mistake it for the final
candidate.

If the verified image is already present, from the repository root after the
normal TLS setup, start an independent proof profile. Choose an unused port and
fresh project name; these example values are also suitable for the audio proof.
They must not refer to a running desktop or its shared files.

```sh
docker image inspect wo-selkies-daily:first-frame3 --format '{{.Id}}'
export COMPOSE_FILE=compose.yaml:compose.release.yaml
export COMPOSE_PROJECT_NAME=wo-audio-clip
export WEBTOP_IMAGE=wo-selkies-daily:first-frame3
export WEBTOP_PORT=3544
export WEBTOP_SHARE=./shared/wo-audio-clip
mkdir -p "$WEBTOP_SHARE"
docker compose up -d --no-build --pull never
WEBTOP_EXPECT_OUTPUT_PREFIX=WEBTOP-CPU WEBTOP_EXPECT_VFR=true sh check.sh
```

Open <https://127.0.0.1:3544/>. The separately named project creates its own
Linux home volume and shares only the specified host directory. Caddy still
publishes to loopback, using the existing local TLS certificate. Use the same
environment when stopping the proof stack:

```sh
docker compose down
```

No `-v` is needed; the separate test home remains. Your normal app at
<https://127.0.0.1:3001/> is not changed.

For developers without the local image, the
[renderer experiment](../experiments/standalone-desktop/README.md) and
[native Selkies build](../experiments/selkies-slot-damage/README.md) document
the staged build prerequisites and pinned sources. The final
[`Dockerfile.daily`](../experiments/standalone-desktop/Dockerfile.daily)
expects the ABI-matched local compiler and resize trial images; it is not a
self-contained build from a clean clone. The daily Dockerfile now applies the
browser patch directly. The separate
[`Dockerfile.first-frame`](../experiments/selkies-slot-damage/Dockerfile.first-frame)
is only a fast derivative of the *pre-fix* integrated image, not an additional
step for an already patched image.

### Repeat the automated checks

With the disposable project running, Node.js 22+, Chrome, and the local TLS
files, use the certificate's public-key fingerprint for the isolated browser
profile. The first-picture probe intentionally alters only that test browser's
decoder input and uses its own clipboard implementation.

```sh
export WEBTOP_TEST_SPKI="$(openssl x509 -in .tls/server/cert.pem -pubkey -noout |
  openssl pkey -pubin -outform der |
  openssl dgst -sha256 -binary | openssl base64)"
WEBTOP_SAME_SIZE_REPEATS=4 WEBTOP_SAME_SIZE_IDLE_MS=10000 \
  node experiments/render-profile/resize-negotiation.mjs "$COMPOSE_PROJECT_NAME" "$WEBTOP_PORT"
node experiments/render-profile/audio-clipboard.mjs "$COMPOSE_PROJECT_NAME" "$WEBTOP_PORT"
WEBTOP_DROP_FIRST_VIDEO=1 \
  node experiments/render-profile/audio-clipboard.mjs "$COMPOSE_PROJECT_NAME" "$WEBTOP_PORT"
```

The audio/clipboard script requires a dedicated `wo-audio-clip` project (or
a fresh suffix), port at least 3544 and its own home. It deliberately refuses
the main and existing preview desktop.

## Acceptance and promotion

1. In the separate preview, install/open the Chrome app and reopen it at the
   same size after an idle period. Resize, enter/exit fullscreen, change a
   wallpaper and switch workspace. The desktop should appear without requiring
   a workspace switch and the bar/dock should settle at the right geometry.
2. Confirm manual text copy/paste both directions in that actual host browser
   profile and play desktop audio at a comfortable volume. Image clipboard,
   microphone and webcam are not covered by the synthetic audio/text test.
3. Confirm the welcome page links, theme, Folio/Omaview, native terminal, and
   shared-folder behavior. Test sustained scrolling at the same resolution
   and stream quality as the nested backend if performance is a concern.
4. Keep the default source build and earlier image until acceptance. Before
   switching an existing desktop, save open work, record/retain the existing
   image, preserve its home volume and shared folder, and retain the same
   local HTTPS endpoint. Recreate only the desktop service with the selected
   image. Do not run two desktops on the same writable home. Returning to the
   original image uses the same Compose configuration/home; keep that image
   until the replacement is accepted.

Future work: repeat performance comparisons and package a coherent,
reproducible standalone release after acceptance. GPU acceleration and
remote-access modes remain separate development tracks.
