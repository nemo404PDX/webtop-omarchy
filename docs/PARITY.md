# Omarchy desktop parity

Baseline: the [Omarchy 4.6.1 release](https://github.com/omacom/omarchy/tree/v4.6.1), not the total package count of a bare-metal Arch installation. Match the ordinary desktop experience first. Webtop substitutes its own streaming, graphics, session startup and host integration where the full distribution assumes physical hardware or a systemd login session.

## Working today

- Native Quickshell bar, menu, app grid and dock. The dock uses the upstream First app visibility default; only available native pins are present. Browser and Terminal are real stand-in launchers, and legacy Webtop duplicates are hidden from the app grid without removing the tools.
- Native Omarchy theme palettes, icon templates, still wallpapers, GTK and Qt theming. Theme selection changes the entire theme; wallpaper selection changes only the background.
- Folio file manager, PNG thumbnails, floating Quick Look for images and PDFs, Omaview media viewer, Mac shared directory and clipboard. Standard XDG home folders and Folio Open/Save portal work; Chromium actually opened a PNG and saved an identical copy. PDF opens in Papers.
- Plain editor (via Omarchy launcher), Omawrite (Markdown), Omacalc and Pinta run in the fresh trial; calculator verified 7 + 5 = 12, image and toolbar rendering verified in Pinta. Files, Browser, Terminal, Calculator and Write are pinned by default. Existing customized dock pins are preserved.
- Native workspace layouts (tiling, floating, scrolling), window swap and resize, scratchpad, group toggle, dock minimize and restore, fullscreen, and searchable shortcut guide. Browser tests verified the layout cycle, scratchpad, grouping, and minimize/dock restore. Native floating titlebars are compiled against the patched compositor. Quake console opens a Foot terminal on first use and resizes to the native half-height panel. Notification history, Foot, LazyVim, Lazygit, tmux, btop and Yazi are available.
- Both Mac Option keys forward as Linux Alt in the browser. Browser-reserved and host-reserved shortcuts may still require a Webtop equivalent.

## Remaining desktop work

| Area | Gap |
| --- | --- |
| Window workflow | Remaining specialized native window rules and newer titlebar features; basic upstream titlebars, layout modes, Quake console and minimize/restore are working. |
| Browser streaming | Nested resize correction verified; separate standalone renderer passed real Retina Chrome app-mode geometry and wallpaper tests, then eight browser geometry targets and intentional first-picture loss recovery. Manual installed-PWA acceptance and sustained frame pacing remain open. |
| Capture | QR decoding, region recording, microphone and webcam capture need end-to-end validation. Native screenshot, annotation, OCR, color picker and CPU full-screen recording (with and without desktop audio) verified. Standalone browser audio decoded a synthetic tone and text clipboard passed in both directions; actual host clipboard permissions and manual copy/paste remain unverified. |
| Themes and development | Aether 5.3.0 fails when WebKit attempts to launch bubblewrap under the current Docker namespace policy; not enabled by default. Optional motion wallpapers remain separate. Native LazyVim and Lazygit verified. |

Hardware controls, distro installation/upgrades, access modes and authentication are separate from desktop parity.

## Browser resize verification

A macOS fullscreen transition requested 1728×1084, then 1728×1046 about 560 ms later. The encoder restarted for both, and the nested compositor could retain the old background/dock layout even with full redraw enabled. Waiting 1 second for the viewport to settle suppresses the redundant resize. A lightweight in-compositor timer repairs persistent layer geometry after a size change (height-only changes were also reproducible); it does not force full redraws continuously. The Chrome trial confirmed matching stream/output/layer dimensions for 1670×1046 → 1728×1046 → 1728×1084 → 1728×1046 and visible top bar and dock. This describes the nested backend. The subsequent standalone preview passed five real macOS Chrome app-mode window checks (including Retina fullscreen and restore) and an actual wallpaper change in a temporary Chrome profile. The final browser recovery candidate passed the additional tests listed in the [preview guide](PREVIEW.md); the user-installed PWA and physical host clipboard still need manual acceptance.

## Fresh-profile test

Use a separate Compose project, **and a separate empty host shared directory**:

```sh
COMPOSE_PROJECT_NAME=wo-fresh WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-fresh sh session.sh omarchy
COMPOSE_PROJECT_NAME=wo-fresh WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-fresh sh check.sh
```

A fresh project creates a new home volume; the explicit share prevents tests from touching the normal host shared files. Check the empty workspace and dock, then open an app, switch themes, try the keyboard and preview a local PNG. Stop the trial with `docker compose -p wo-fresh down` (without `-v`).

## Native capture and editing verification

- Omasnap 1.27.0 saved an actual 1920×1080 screenshot, and in Chrome the region shortcut saved a synthetic terminal selection. The actual editor was opened, a red arrow drawn and a new PNG saved with Ctrl+S.
- Ctrl+F8 recognized `WEBTOP CAPTURE 2468` from the streamed desktop; Ctrl+F9 copied the picked color `#1A1B26`. CPU screen recording produced a 1920×1080 three-second H.264 MP4; a second recording captured H.264 plus two-channel AAC desktop audio from a synthetic tone. The native recording commands support region and audio flags; no claim about actual host microphone/webcam.
- Omarchy titlebars v0.2.2 was built against the exact 0.56.1 patched Hyprland headers; v0.7.4 failed to compile against the older API. Floating Foot windows showed native titlebars and controls; browser layout and grouping tests passed. The Quake console seeds Foot rather than an agent installer.
- Native LazyVim configuration loaded Tokyo Night and opened a real Markdown file, alongside Lazygit showing the disposable repository’s initial commit. Existing configuration is preserved.

Repeat the browser capture smoke test against the isolated trial (requires Chrome, Node.js 22+ and the trusted local TLS root; workspace 8 must be empty):

```sh
node benchmarks/browser-capture.mjs wo-fresh 3443
```

It creates a synthetic terminal fixture, checks actual browser keyboard/mouse actions, checks recognized text and picked color, and verifies that a new PNG was saved.

## Build status

Official pinned Folio, Omaview, QtEngine, Plain, Omawrite, Omacalc and Pinta ARM packages are verified by checksum and signature. The desktop and file workflows have been verified in an isolated trial image. The optimized renderer and runtime now build from one Arch ARM dependency snapshot without local precompiled binaries. The fresh image resolves libhyprgraphics.so.8 and libdisplay-info.so.4 and successfully starts the streamed Omarchy session. See [performance measurements](PERFORMANCE.md) for the tested software-rendering tradeoffs.

See the [main README](../README.md) for the supported workflow and shortcuts.

### Chromium window controls

The pinned Omarchy browser rules exclude Chromium’s self-drawn title bar from the floating Hyprland titlebar plugin. Client-side Wayland minimize requests do not move a window to Omarchy’s dock; **Option + M** uses the native dock minimize script. Webtop Omarchy overrides the Selkies GTK schema default to `:close`, leaving only the Close button on Chromium’s self-drawn header. Existing explicit user preferences and native floating-titlebar controls remain intact. The live setting can be changed with `gsettings set org.gnome.desktop.wm.preferences button-layout ':close'` on the desktop’s session bus. The GTK setting changes immediately, but Chromium needs to close and reopen to redraw its header. This applies to Chromium inside the Linux desktop, not the macOS host browser controls.
