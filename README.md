# Webtop Omarchy

Run [Omarchy’s desktop shell](https://github.com/omacom/omarchy/tree/v4.6.1/shell) on an Apple Silicon Mac with Docker Desktop. Open it in a browser or install it as a standalone Chrome app. Hyprland runs inside Arch Linux ARM, and Selkies streams the desktop over local HTTPS.

![Omarchy desktop in a standalone macOS window with a workspace bar and the Eyes Wide wallpaper](docs/images/desktop.png)

*To get this look, choose **Last Horizon** with F4, then **Eyes Wide** with Shift + F4.*

[Quick start](#quick-start) · [Host setup & GPU walkthrough](docs/HOST-SETUP.md) · [Shortcuts](#keyboard) · [Mac file sharing](#mac-file-sharing-and-clipboard) · [What stays local](#what-stays-local) · [Build details](#upstream-and-overrides) · [Desktop parity](docs/PARITY.md) · [Performance](docs/PERFORMANCE.md) · [Standalone renderer preview](docs/PREVIEW.md)

## Quick start

You’ll need an Apple Silicon Mac, Docker Desktop running, an internet connection, about 5 GiB of Docker memory and at least 25 GiB of free disk space. The first prebuilt ARM64 CPU release has passed local tests, but is not yet available on Docker Hub. For now clone the repository and use the source setup:

```sh
git clone https://github.com/nemo404PDX/webtop-omarchy.git
cd webtop-omarchy
sh setup.sh
```

The [versioned release candidate](docs/releases/0.1.0-arm64.md) targets `nemo404pdx/webtop-omarchy:0.1.0-arm64`. When the registry upload is verified, `sh release.sh` will pull it without compiling locally.

1. Check the certificate name and fingerprint printed by the script. If you approve, it adds the project’s local HTTPS root to your macOS login Keychain. Repeat runs reuse the certificate.
2. Let Docker build the desktop and start it. The first compile can take considerably longer than a cached rebuild; no Homebrew packages are required.
3. Open [https://127.0.0.1:3001/](https://127.0.0.1:3001/) or [https://localhost:3001/](https://localhost:3001/). For a window without tabs, use Chrome’s **Install** option. Keep using the same address so Chrome recognizes the installed app.
4. Run `sh check.sh` to verify HTTPS, Hyprland, the shell, the active theme and the shared folder. Stop with `docker compose down`; the home volume remains.

If a browser remembers an earlier certificate warning, restart it. In Firefox, check that automatic trust of third-party OS roots is enabled in Privacy & Security. For local source development, run `sh setup.sh` instead; it builds Omarchy and can take considerably longer. For the lightweight Sway source session, run `WEBTOP_SESSION=sway sh setup.sh`. Switching between release and source in the same checkout replaces the desktop container; save your work first. The home volume and shared folder remain.

> [!WARNING]
> Keep the service on loopback. Anyone who can reach it can control the desktop without a password. The bundled Wayland Chromium launcher disables the browser sandbox and uses basic password storage. Avoid sensitive logins and untrusted sites.

## Standalone CPU renderer preview

The supported setup above still uses the nested Hyprland/Selkies path. A separate
standalone CPU renderer candidate now runs Hyprland directly on an SHM-backed
virtual display and streams its external Wayland socket using Selkies. It
preserves Omarchy's desktop, themes, native apps, file sharing and local HTTPS,
without requiring GPU passthrough or a modified host kernel. Damage-driven
scheduling avoids repeated rendering on an idle desktop. The candidate also
includes targeted resize and first-picture recovery fixes.

The Dec. 30 candidate passed browser geometry, audio, two-way text clipboard
and intentional startup-picture-loss tests. The preceding renderer passed real
Retina Chrome app-mode window tests. Manual acceptance of the installed Chrome
app and physical host clipboard is still pending. Neither the normal source
setup nor the pending Docker Hub release has switched to this backend.

See the [preview and acceptance guide](docs/PREVIEW.md) for the isolated launch,
test results, remaining checks and return to the existing desktop.

## First launch

The Omarchy session uses `omarchy` as both its Linux username and container hostname. Run `whoami` and `hostname` in Foot to check them. The compact prompt hides both by default. The home directory remains `/config` with UID and GID 1000. The Mac connects through the same loopback address.

Choose **Ctrl + Space → Desktop → About Omarchy** or search for **About Omarchy** in the F3 app grid. Press any key in the window to close it.

Run `fastfetch` for a system summary showing the pinned Omarchy desktop release and the underlying Arch Linux ARM system. Use `omarchy-version` for just the release number.

A fresh profile opens in **Tokyo Night** with the dock visible on empty workspaces. Click inside the stream, then press **Option + Enter** to open Foot and **Ctrl + Space** to bring up the menu over it. You can also click the Omarchy icon at the top left.

![The Omarchy launcher open over a Foot terminal, showing Apps, Files, Mac Shared, Themes and Wallpaper](docs/images/terminal-menu.png)

On Mac keyboards, hold **Fn** if the function keys control hardware. **Option + K** opens the native searchable keyboard guide (the text cheat sheet remains available as `webtop-keys`). If the browser intercepts a shortcut, use the menu.

| Shortcut | Action |
| --- | --- |
| Ctrl + Space or F2 | Open the Omarchy menu |
| F3 | Search installed apps |
| F4 | Preview and select a theme |
| F5 or Shift + F4 | Choose a wallpaper for this theme |
| F10 | Open Mac Shared in Folio |
| Option + Enter | Open Foot |

In the theme picker, type part of a name and press Enter. Escape cancels. The bar, menus, borders, wallpaper and Foot follow the selection. GTK apps use Omarchy’s native Adwaita light or dark mode. Folio (Files) and Omaview follow the generated QtEngine palette, and app-grid/dock icons use the selected Omarchy icon set. Webtop includes the official still wallpapers. Video loops, intros and browser recoloring are disabled. From a terminal, use `omarchy theme list`, `omarchy theme set "Gruvbox"`, and `omarchy theme current`. The choice persists in the home volume.

## Wallpapers

Press **F5** or **Shift + F4**, or choose **Wallpaper** in the Omarchy menu. Browse with the arrow keys and press Enter to apply or Escape to cancel. Each theme starts with its first numbered image. Your selections persist independently in the home volume. Run `omarchy theme bg next` to cycle.

Drop a still JPG, PNG or WebP in **Mac Shared → Wallpapers** and reopen the picker. Use a theme subfolder such as `shared/Wallpapers/retro-82/` to restrict an image to one theme. Files stay in place. If a selected file is missing when a theme loads, the first available image is used. The generated logo is a fallback for a theme with no images.

The Dockerfile verifies the SHA-256 of the architecture-independent [Omarchy stills](https://github.com/omacom/omarchy-themes-backgrounds) package and extracts the images and license. The pinned release contains 101 images across 24 themes.

## Desktop tools

The native dock uses Omarchy’s First app setting: visible on empty workspaces, retracting when a window opens, and revealing when the pointer reaches the edge. Files, Browser, Terminal, Calculator and Write are pinned. Right-click its Apps button to change visibility, position or backdrop; pin or unpin apps from their dock menus. Use Ctrl + Space → Desktop → Close focused window if the browser consumes the shortcut. Use Ctrl + Space to launch Files (Folio), Neovim, Yazi, Tmux or System monitor (btop). F3 opens the native app grid; legacy Xfce/Webtop duplicate launchers are hidden only there. Yazi, Themes and Keyboard Shortcuts remain available through the Omarchy menu. Tmux opens or attaches to the Work session. Use Ctrl + B then D to detach. Sessions live only as long as the container runs.

Open a new Foot terminal for Omarchy’s Bash history, completion, Starship prompt and selected aliases. Personal `~/.bashrc` settings load afterwards. First launch seeds missing Starship, tmux and btop files in `~/.config` without replacing existing ones. The btop palette follows the active theme when opened. It runs without elevated capabilities, so some counters may be unavailable. Neovim uses Omarchy’s pinned LazyVim configuration and packaged plugin cache; existing user configurations are not overwritten. Lazygit uses the native Omarchy configuration. Run `lg` from a Git repository.

| Command | Action |
| --- | --- |
| `n file` | Edit with Neovim |
| `t` | Attach to tmux or create Work |
| `y` | Browse with Yazi |
| `ls`, `lt` | List files or show a tree with eza |
| `ff`, `eff` | Find with fzf and bat previews, or edit the selection |
| `z name` | Jump to a previously visited directory using zoxide |
| `g` | Run Git |

## Desktop controls

Open **Ctrl + Space → Desktop** for clipboard history and alerts; use **Capture** for native screenshots, OCR, color picking and recordings. Type Desktop in the menu if the list is clipped. Silence alerts and Resume alerts toggle Do Not Disturb inside Webtop.

| Shortcut | Action |
| --- | --- |
| F6 | Search clipboard history |
| F7 / Shift + F7 | Replay recent alerts / dismiss visible alerts |
| F8 / F9 | Native region / full-screen screenshot |
| Shift + F8 / Shift + F9 | Copy a region / full screen to the Webtop clipboard |
| Ctrl + F8 / Ctrl + F9 | OCR text to clipboard / pick a color |
| Shift + F10 | Start or stop full-screen recording |
| Ctrl + Shift + 1–0 | Move the focused window to another workspace |

For regions, drag to select or press Escape to cancel. **Omasnap** is the actual native screenshot and annotation application: edit from the saved screenshot notification, draw arrows or highlight, then save or copy. Open **Capture → Saved screenshots** for `~/Pictures/Screenshots`. OCR, color picking and QR decoding use the upstream tools; recordings use `wf-recorder` with CPU H.264 and save under `~/Videos`. Choose the desktop-audio recording entry to capture session sound. Microphone and webcam capture are not verified; the capture excludes the Mac desktop and browser frame.

Omarchy stores up to 500 clipboard entries in the home volume, including images and any text synced into Webtop. Avoid copying secrets. In F6, select with the arrows, press Enter to paste or Shift + Enter to copy, Delete to remove one entry, or Shift + Delete to request a history wipe. Paste uses Shift + Insert and depends on the destination app. Mac clipboard sync depends on browser permissions and format support.

## Mac file sharing and clipboard

Folio is the native Omarchy file manager. Select an image and press **Space** for Quick Look, or open it in Omaview with Enter/double-click. Folio and Omaview are installed from pinned official ARM64 packages. PDF Quick Look uses Qt PDF; opening a PDF launches Papers. Chromium and other portal-aware applications use Folio for Open and Save dialogs, without a separate screen-sharing portal. The usual XDG home folders are created on first startup. Plain is the default text editor through Omarchy’s editor launcher; Markdown opens in Omawrite. Omacalc and Pinta are also available in the app grid.

Open the repo’s **shared** folder in Finder with `open ./shared`. In Omarchy press **F10** (Fn + F10 on some Macs) or select **Mac Shared** in the menu. The same directory is mounted at `/shared` and linked as `~/Shared` if that name is available. The Selkies toolbar’s **Files** section uploads and downloads from this directory as well.

Changes and deletions affect both sides immediately. The directory lives on the Mac outside the Docker volume and is excluded from Git and the build context. Only place files here that you want desktop applications and anyone with access to the stream to read and modify. To use another directory, set `WEBTOP_SHARE` to a dedicated folder in `.env` and recreate the session after saving your work. Separate Compose profiles should set their own share if isolation matters.

Under **Show toolbar → Clipboard**, Send to session, Receive from session, Seamless and Image Support default to on. The browser can remember different settings. For automatic sync, allow clipboard access for the Webtop origin if prompted. Use Command+C/V on the Mac, Ctrl+C/V in Linux apps, or Ctrl+Shift+C/V in Foot. If the browser blocks automatic sync, paste into or copy from the toolbar’s Clipboard box. For manual transfers only, turn off Seamless. Text and images that reach Webtop can persist in F6 history.

To change defaults in `.env`, use `WEBTOP_CLIPBOARD=true` (both), `in` (browser to desktop), `out` (desktop to browser) or `false`. Set `WEBTOP_SEAMLESS=false` for manual transfers or `WEBTOP_CLIPBOARD_IMAGES=false` to disable binary sync. Recreate the session to apply Compose changes.

## Keyboard

Click inside the stream first. Both Option keys send Linux Alt on a Mac. Use the host input method or paste special characters when needed. Command-to-Control remains governed by the Webtop setting. Some browser and macOS shortcuts cannot be forwarded in a regular window.

| Keys | Action |
| --- | --- |
| Alt + Enter | Open Foot (xterm on i3) |
| Alt + B | Open the Chromium start page |
| Control + 1–0 or Alt + 1–0 | Switch workspace in Omarchy |
| Alt + Shift + 1–0 | Move window to workspace |
| Alt + arrows | Focus a neighboring window |
| Alt + F | Toggle fullscreen |
| Alt + Shift + F | Maximize window |
| Alt + J | Toggle split direction |
| Alt + L / Alt + Shift + L | Cycle tiled, floating and scrolling workspace layouts |
| Alt + M | Minimize into the dock; click its icon to restore |
| Alt + S / Alt + Shift + S | Toggle scratchpad / move window into it |
| Alt + Grave / Alt + Shift + Grave | Toggle Quake console / move window into it |
| Alt + G | Toggle window grouping |
| Alt + Shift + arrows | Swap tiled windows |
| Alt + - / = | Resize window horizontally |
| Alt + left/right mouse drag | Move / resize a window |
| Alt + Tab / Alt + Shift + Tab | Cycle windows |
| Alt + O | Pop or pin window |
| Ctrl + Shift + Q or Alt + Shift + Q | Close the focused window |

## What stays local

A fresh clone recreates the desktop defaults. Your personal session stays on the machine that created it.

| Location | Contents | How it gets there |
| --- | --- | --- |
| Git repository | Build scripts, desktop settings, app icon and the two screenshots in this guide | Checked out with the source |
| Docker image | Omarchy shell, applications, themes, official wallpapers and upstream license files | Downloaded or built during setup |
| `.tls/` | Local HTTPS files | Generated locally and ignored by Git |
| Docker volume `home` | Linux home at `/config`, including profiles, theme choices, clipboard history and screenshots | Created on first launch and reused across sessions |
| `shared/` | Files exchanged with Finder, including custom wallpapers | Mounted read-write from the Mac and ignored by Git |
| `.env` | Optional local settings such as `WEBTOP_PORT` and `TZ` | Create locally to override port 3001 or `America/Los_Angeles` |

The default configuration mounts a dedicated shared directory. Your entire Mac home directory and Docker socket stay outside the desktop. If you change `WEBTOP_SHARE`, choose a dedicated directory outside the repository or explicitly ignore the new path.

Run `docker compose down` to stop the containers and keep the home volume. Run `sh session.sh omarchy` to start again. **Adding `-v` to the shutdown command deletes the home volume**, including files saved only inside it.

## Local HTTPS

Caddy publishes only the loopback port and proxies HTTP and WebSockets to `desktop:3000` on the shared Compose network. The desktop has no published ports. Only Caddy mounts the server key, read-only. The one-use signing key is discarded after issuance. Keep `.tls` private and generate fresh files per machine.

The certificate lasts 365 days. For renewal, remove the old root trust, move the old files aside, then run setup again.

```sh
security remove-trusted-cert .tls/root.pem
mv .tls ".tls-$(date +%s)"
sh setup.sh
```

Remove any obsolete Webtop Omarchy Local certificate from the login Keychain using Keychain Access. On other platforms, use `sh setup-tls.sh` with OpenSSL 3, trust `.tls/root.pem` using your OS certificate settings and run `sh session.sh omarchy`.

## Change session

Save your work first. Switching sessions recreates the desktop and closes its windows. All four share the same home volume. The selection applies to that invocation. Plain Compose builds and setup default to Omarchy. The renderer builds inside Docker, using the same package database as the desktop runtime.

| Command | Session |
| --- | --- |
| `sh session.sh omarchy` | Official Quickshell desktop, app grid and themes |
| `sh session.sh hyprland` | Previous lightweight panel and Chromium start page |
| `sh session.sh sway` | Sway on Wayland with the same panel |
| `sh session.sh i3` | Original i3 on X11 |
| `sh check.sh` | Check TLS and the active shell. Fallback sessions expect Chromium open |

To test a separate profile with its own shared folder, use `COMPOSE_PROJECT_NAME=wo-trial WEBTOP_PORT=3443 WEBTOP_SHARE=./shared/wo-trial sh session.sh sway`. Stop that session with `docker compose -p wo-trial down`.

## Upstream and overrides

This independent adaptation uses [LinuxServer Webtop](https://docs.linuxserver.io/images/docker-webtop/), its s6 services and the Arch Linux ARM repositories. The [Dockerfile](Dockerfile) fetches Omarchy 4.6.1 at commit `9cf54d3968224fa84cb3e8e8c326b62a0f6f4a6c` into the build stage. The runtime tree lives under `/opt/omarchy`. Changes are kept in `overrides/` and applied to the image by [the install script](overrides/install.sh). The overrides disable the theme preview shader mask for Qt software rendering, provide a smaller menu and bar, launch desktop entries without systemd scopes, and render the official templates without system-wide provisioning. Hardware controls, lock, idle and OS updates are excluded. Avoid running distro provisioning or updater scripts against the container.

To change versions, review the pinned source, menu format and IPC methods together. Test the new build with `COMPOSE_PROJECT_NAME=wo-shell WEBTOP_PORT=3443 sh session.sh omarchy` and run `COMPOSE_PROJECT_NAME=wo-shell sh check.sh`. Verify F2, F3, F4, launching Chromium and Foot, and persistence after a restart. Stop the test using `docker compose -p wo-shell down`.

## Performance

The current nested backend uses a one-second settling interval before changing the remote resolution. A nested Hyprland layer-layout mismatch is repaired after the size settles, without restarting the desktop or changing workspaces. Omarchy redraws changed areas by default. If you see flicker or stale pixels, choose **Ctrl + Space → Desktop → Full redraws**. To switch back, choose **Partial redraws** in the same menu. Both changes apply immediately and persist in the home volume across restarts and theme switches. In Foot you can also run `webtop-render status`, `webtop-render full` or `webtop-render partial`.

From the Mac repo directory, run `sh performance.sh` for a ten-second sample or `sh performance.sh 30` for a longer one. It reports compositor resolution, configured refresh rate, average container CPU (100% is one logical core) and container memory including cache. It does not measure browser latency or total Mac memory. Compare modes with the same window size and workload, after the notification fades. Partial redraws can reduce work for small updates, but measured idle CPU varies with the session and display size.

On Retina displays, keep CSS scaling enabled. The Apple Silicon Docker VM tested here does not expose a DRI graphics device; the desktop uses Mesa CPU rendering. `WEBTOP_RENDER_THREADS=auto` selects up to three rendering workers, leaving one available CPU for encoding and other work. Override with a positive integer in `.env` and recreate the session. Three workers gave noticeably more motion throughput on the tested four-vCPU VM without changing resolution or compression quality. See [measured results](docs/PERFORMANCE.md).

## Graphics and rebuilds

The stock Arch ARM Hyprland package needs a graphics buffer allocator unavailable on this Docker Desktop VM. The build uses Hyprland 0.56.1 and Aquamarine 0.14.0 with [third-party shared-memory and surfaceless EGL patches](https://github.com/BlackFireAlex/omarchy-android/tree/0f4cee8336559f2bd54d805ccd44b68ff4d8658e/patches). Only those two patches are applied by the normal source build; the [standalone renderer preview](docs/PREVIEW.md) carries separate experimental allocator and capture changes. Source revisions and patch hashes live in `wayland/compile.sh`. The Dockerfile pins the base image by digest. Arch packages roll forward, so builds at different times can install different versions. Review the digest and rebuild periodically for browser and system updates.

Floating workspace titlebars are the genuine upstream Omarchy v0.2.2 plugin, compiled against the exact patched Hyprland 0.56 headers. Newer titlebar versions use an incompatible Hyprland API. The runtime uses `/opt/sw` for the custom binaries, Mesa llvmpipe for CPU rendering and Selkies CSS scaling to avoid double scaling on Retina. In the nested default, Hyprland composites the cursor into the stream and keeps variable frame scheduling off so the last keystroke is displayed. The standalone preview instead uses damage-driven variable frame scheduling, with explicit wake and first-picture recovery when required. Blur, shadows and animations are disabled. On slower hosts, reduce the browser window size. Use `WEBTOP_SCALE=1` unless you need larger Hyprland controls.

The renderer is compiled with `-O2` by default with two concurrent compiler jobs. Docker copies the compiled binaries directly from the compiler stage into the runtime, so stale host-side binaries cannot be mixed with new runtime libraries. The compiler and runtime share one Arch ARM package database. To refresh package metadata and rebuild explicitly, run the following from the repository root.

```sh
docker build --no-cache-filter base --target omarchy -t webtop-omarchy-desktop .
sh session.sh omarchy
```

For a controlled before/after performance comparison, run the browser benchmark only against a **disposable, separately named Compose project** with its own home and share. It uses a fresh headless Chrome profile, fixes the viewport to 1728×1046, measures 10 seconds idle and 12 seconds of controlled Foot scrolling, and reports container CPU, per-process CPU attribution and presented-video frame callback timing. Idle video callbacks can be zero because unchanged frames are not encoded. Node.js 22+ and Chrome are optional benchmark tools, not setup dependencies.

```sh
node benchmarks/browser-stream.mjs wo-fresh 3443 baseline tiled 20
node benchmarks/browser-stream.mjs wo-fresh 3443 heavy tiled 40
```
