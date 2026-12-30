# Omarchy desktop parity

Baseline: the [Omarchy 4.6.1 release](https://github.com/omacom/omarchy/tree/v4.6.1), not the total package count of a bare-metal Arch installation. Match the ordinary desktop experience first. Webtop substitutes its own streaming, graphics, session startup and host integration where the full distribution assumes physical hardware or a systemd login session.

## Working today

- Native Quickshell bar, menu, app grid and dock. The dock uses the upstream First app visibility default; only available native pins are present. Browser and Terminal are real stand-in launchers, and legacy Webtop duplicates are hidden from the app grid without removing the tools.
- Native Omarchy theme palettes, icon templates, still wallpapers, GTK and Qt theming. Theme selection changes the entire theme; wallpaper selection changes only the background.
- Folio file manager, PNG thumbnails, floating Quick Look for images and PDFs, Omaview media viewer, Mac shared directory and clipboard. Standard XDG home folders and Folio Open/Save portal work; Chromium actually opened a PNG and saved an identical copy. PDF opens in Papers.
- Plain editor (via Omarchy launcher), Omawrite (Markdown), Omacalc and Pinta run in the fresh trial; calculator verified 7 + 5 = 12, image and toolbar rendering verified in Pinta. Files, Browser, Terminal, Calculator and Write are pinned by default. Existing customized dock pins are preserved.
- Native workspace layouts (tiling, floating, scrolling), window swap and resize, scratchpad, group toggle, dock minimize and restore, fullscreen, and searchable shortcut guide. Browser tests verified the layout cycle, scratchpad, grouping, and minimize/dock restore. Screenshots, notification history, Foot, Neovim (standard package), tmux, btop and Yazi are available.
- Both Mac Option keys forward as Linux Alt in the browser. Browser-reserved and host-reserved shortcuts may still require a Webtop equivalent.

## Remaining desktop work

| Area | Gap |
| --- | --- |
| Window workflow | Floating titlebars (matching Hyprland plugin), more group/workspace shortcuts, Quake console, and remaining native window rules. Basic layout modes and minimize/restore are working. |
| Browser streaming | Resize debounce and targeted layer-layout correction verified in Chrome on the exact failing viewport sequence; check macOS fullscreen/PWA behavior on the real device and measure sustained frame pacing/CPU. |
| Capture | Omasnap annotation, color picker, OCR and screen recording. |
| Themes and development | Aether, native Neovim configuration, Lazygit, terminal integration, optional motion wallpapers. |

Hardware controls, distro installation/upgrades, access modes and authentication are separate from desktop parity.

## Browser resize verification

A macOS fullscreen transition requested 1728×1084, then 1728×1046 about 560 ms later. The encoder restarted for both, and the nested compositor could retain the old background/dock layout even with full redraw enabled. Waiting 1 second for the viewport to settle suppresses the redundant resize. A lightweight in-compositor timer repairs persistent layer geometry after a size change (height-only changes were also reproducible); it does not force full redraws continuously. The Chrome trial confirmed matching stream/output/layer dimensions for 1670×1046 → 1728×1046 → 1728×1084 → 1728×1046 and visible top bar and dock. Physical fullscreen retest remains necessary.

## Fresh-profile test

Use a separate Compose project, **and a separate empty host shared directory**:

```sh
COMPOSE_PROJECT_NAME=wo-fresh WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-fresh sh session.sh omarchy
COMPOSE_PROJECT_NAME=wo-fresh WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-fresh sh check.sh
```

A fresh project creates a new home volume; the explicit share prevents tests from touching the normal host shared files. Check the empty workspace and dock, then open an app, switch themes, try the keyboard and preview a local PNG. Stop the trial with `docker compose -p wo-fresh down` (without `-v`).

## Build status

Official pinned Folio, Omaview, QtEngine, Plain, Omawrite, Omacalc and Pinta ARM packages are verified by checksum and signature. The desktop and file workflows have been verified in an isolated trial image. Rolling Arch ARM packages can change ABI: a rebuild with December 30's package metadata succeeds at installation, but the locally cached renderer links to older libhyprgraphics and libdisplay-info SONAMEs. Do not deploy that fresh image with the stale renderer. Rebuild the renderer against a compatible dependency set and verify actual streamed startup before promotion.

See the [main README](../README.md) for the supported workflow and shortcuts.
