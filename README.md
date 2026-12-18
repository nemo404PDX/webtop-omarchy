# webtop-omarchy

A browser desktop for Apple Silicon built with the official [Omarchy 4.6.1 shell](https://github.com/omacom/omarchy/tree/v4.6.1/shell), Hyprland, Arch Linux ARM, and [LinuxServer Webtop](https://docs.linuxserver.io/images/docker-webtop/). Selkies streams the session through Caddy. This is an independent container adaptation. It uses Webtop's s6 services and the Arch Linux ARM repositories.

## First launch

An empty workspace opens in Tokyo Night. Click the Omarchy icon at the upper left or press **Control + Space**. Launch Terminal or Chromium from this menu, or choose Apps for a searchable grid. On a Mac, hold Fn if your function keys control hardware.

| Shortcut | Action |
| --- | --- |
| Ctrl + Space or F2 | Open the Omarchy menu |
| F3 | Search installed apps |
| F4 | Preview and select a theme |
| F5 or Shift + F4 | Choose a wallpaper for this theme |
| Option + Enter | Open Foot |

In the theme picker, type part of a name and press Enter. Escape cancels. The bar, menus, borders, wallpaper and Foot follow the selection. Webtop includes the official still wallpapers. Video loops, intros and browser recoloring are disabled. From a terminal, use `omarchy theme list`, `omarchy theme set "Gruvbox"`, and `omarchy theme current`. The choice persists in the home volume.

## Wallpapers

Press **F5** or **Shift + F4**, or choose **Wallpaper** in the Omarchy menu. Browse with the arrow keys and press Enter to apply or Escape to cancel. Each theme starts with its first numbered image. Your selections persist independently in the home volume. Run `omarchy theme bg next` to cycle.

Drop a still JPG, PNG or WebP in **Mac Shared → Wallpapers** and reopen the picker. Use a theme subfolder such as `shared/Wallpapers/retro-82/` to restrict an image to one theme. Files stay in place. If a selected file is missing when a theme loads, the first available image is used. The generated logo is a fallback for a theme with no images.

The Dockerfile verifies the SHA-256 of the architecture-independent [Omarchy stills](https://github.com/omacom/omarchy-themes-backgrounds) package and extracts the images and license. The pinned release contains 101 images across 24 themes.

## Desktop tools

The dock starts hidden. Use Ctrl + Space to launch Files (Thunar), Neovim, Yazi, Tmux or System monitor (btop). F3 still opens the app grid. Tmux opens or attaches to the Work session. Use Ctrl + B then D to detach. Sessions live only as long as the container runs.

Open a new Foot terminal for Omarchy’s Bash history, completion, Starship prompt and selected aliases. Personal ~/.bashrc settings load afterwards. First launch seeds missing Starship, tmux and btop files in ~/.config without replacing existing ones. The btop palette follows the active theme when opened. It runs without elevated capabilities, so some counters may be unavailable. Neovim uses the standard Arch package without a plugin bootstrap.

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

Open **Ctrl + Space → Desktop** for clipboard history, screenshots and alerts. Type Desktop in the menu if the list is clipped. Silence alerts and Resume alerts toggle Do Not Disturb inside Webtop.

| Shortcut | Action |
| --- | --- |
| F6 | Search clipboard history |
| F7 / Shift + F7 | Replay recent alerts / dismiss visible alerts |
| F8 / F9 | Save a region / full Webtop screen as a PNG |
| Shift + F8 / Shift + F9 | Copy a region / full screen to the Webtop clipboard |
| Ctrl + Shift + 1–9 | Move the focused window to another workspace |

For regions, drag to select or press Escape to cancel. Open **Desktop → Saved screenshots** for ~/Pictures/Screenshots in the persistent home volume. The capture uses Grim and Slurp inside Hyprland. It excludes the Mac desktop and browser frame.

Omarchy stores up to 500 clipboard entries in the home volume, including images and any text synced into Webtop. Avoid copying secrets. In F6, select with the arrows, press Enter to paste or Shift + Enter to copy, Delete to remove one entry, or Shift + Delete to request a history wipe. Paste uses Shift + Insert and depends on the destination app. Mac clipboard sync depends on browser permissions and format support.

## Mac file sharing and clipboard

Open the repo’s **shared** folder in Finder with `open ./shared`. In Omarchy press **F10** (Fn + F10 on some Macs) or select **Mac Shared** in the menu or Thunar sidebar. The same directory is mounted at `/shared` and linked as `~/Shared` if that name is available. The Selkies toolbar’s **Files** section uploads and downloads from this directory as well.

Changes and deletions affect both sides immediately. The directory lives on the Mac outside the Docker volume and is excluded from Git and the build context. Only place files here that you want desktop applications and anyone with access to the stream to read and modify. To use another directory, set `WEBTOP_SHARE` to a dedicated folder in .env and recreate the session after saving your work. Separate Compose profiles should set their own share if isolation matters.

Under **Show toolbar → Clipboard**, Send to session, Receive from session, Seamless and Image Support default to on. The browser can remember different settings. For automatic sync, allow clipboard access for the Webtop origin if prompted. Use Command+C/V on the Mac, Ctrl+C/V in Linux apps, or Ctrl+Shift+C/V in Foot. If the browser blocks automatic sync, paste into or copy from the toolbar’s Clipboard box. For manual transfers only, turn off Seamless. Text and images that reach Webtop can persist in F6 history.

To change defaults in .env, use `WEBTOP_CLIPBOARD=true` (both), `in` (browser to desktop), `out` (desktop to browser) or `false`. Set `WEBTOP_SEAMLESS=false` for manual transfers or `WEBTOP_CLIPBOARD_IMAGES=false` to disable binary sync. Recreate the session to apply Compose changes.

## Run

On macOS with Docker Desktop running, run this from the repository root.

```sh
sh setup.sh
```

The first Hyprland build compiles C++ in Docker and can take several minutes. Allow about 5 GiB of Docker memory and 10 GiB of free disk. For a quicker first run, use `WEBTOP_SESSION=sway sh setup.sh`.

Approve the HTTPS trust prompt after checking the printed certificate name. The script creates a local certificate on first run, adds its root to your login Keychain for SSL, starts Compose and checks both URLs. Re-running it reuses the certificate. No Homebrew packages are required.

Open [localhost](https://localhost:3001/) or [127.0.0.1](https://127.0.0.1:3001/). Restart your browser if it has cached a warning. Firefox should have automatic trust of third-party OS roots enabled in Privacy & Security. Run `sh check.sh` after startup to check both URLs against the project root and verify the compositor, shell IPC, bar, active theme, cursor mode and frame settings.

Caddy publishes only the loopback port and proxies HTTP and WebSockets to desktop:3000 on the shared Compose network. The desktop has no published ports. Only Caddy mounts the server key, read-only. The one-use signing key is discarded after issuance. Keep .tls private and generate fresh files per machine.

The certificate lasts 365 days. For renewal, remove the old root trust, move the old files aside, then run setup again.

```sh
security remove-trusted-cert .tls/root.pem
mv .tls ".tls-$(date +%s)"
sh setup.sh
```

Remove any obsolete Webtop Omarchy Local certificate from the login Keychain using Keychain Access. On other platforms, use `sh setup-tls.sh` with OpenSSL 3, trust .tls/root.pem using your OS certificate settings and run `sh session.sh omarchy`.

Keep the port on loopback. Anyone with access can control the desktop without a password. Chromium runs with its browser sandbox disabled and basic password storage in all three sessions. Avoid sensitive logins and untrusted sites.

## Change session

Save your work first. Switching sessions recreates the desktop and closes its windows. All three share the same home volume. The selection applies to that invocation. Plain Compose builds and setup default to Omarchy. Run setup before the first Compose build to prepare the local renderer binaries.

| Command | Session |
| --- | --- |
| `sh session.sh omarchy` | Official Quickshell desktop, app grid and themes |
| `sh session.sh hyprland` | Previous lightweight panel and Chromium start page |
| `sh session.sh sway` | Sway on Wayland with the same panel |
| `sh session.sh i3` | Original i3 on X11 |
| `sh check.sh` | Check TLS and the active shell. Fallback sessions expect Chromium open |

To test a separate profile, use `COMPOSE_PROJECT_NAME=wo-trial WEBTOP_PORT=3443 sh session.sh sway`. Stop that session with `docker compose -p wo-trial down`.

## Upstream and overrides

The Dockerfile fetches Omarchy commit `9cf54d3968224fa84cb3e8e8c326b62a0f6f4a6c` into the build stage. The runtime tree lives under /opt/omarchy. Changes are kept in `overrides/` and applied to the image by `install.sh`. The overrides disable the theme preview shader mask for Qt software rendering, provide a smaller menu and bar, launch desktop entries without systemd scopes, and render the official templates without system-wide provisioning. Hardware controls, lock, idle and OS updates are excluded. Avoid running distro provisioning or updater scripts against the container.

To change versions, review the pinned source, menu format and IPC methods together. Test the new build with `COMPOSE_PROJECT_NAME=wo-shell WEBTOP_PORT=3443 sh session.sh omarchy` and run `COMPOSE_PROJECT_NAME=wo-shell sh check.sh`. Verify F2, F3, F4, launching Chromium and Foot, and persistence after a restart. Stop the test using `docker compose -p wo-shell down`.

## Graphics and rebuilds

The stock Arch ARM Hyprland package needs a graphics buffer allocator unavailable on this Docker Desktop VM. The build uses Hyprland 0.56.1 and Aquamarine 0.14.0 with [third-party shared-memory and surfaceless EGL patches](https://github.com/BlackFireAlex/omarchy-android/tree/0f4cee8336559f2bd54d805ccd44b68ff4d8658e/patches). Only those two patches are applied. Source revisions and patch hashes live in `wayland/compile.sh`. The package repositories still roll forward, so rebuild and test when updating dependencies.

The runtime uses /opt/sw for the custom binaries, Mesa llvmpipe for CPU rendering and Selkies CSS scaling to avoid double scaling on Retina. Hyprland composites the cursor into the stream and keeps variable frame scheduling off so the last keystroke is displayed. Blur, shadows and animations are disabled. On slower hosts, reduce the browser window size. Use WEBTOP_SCALE=1 unless you need larger Hyprland controls.

The generated .renderer directory is local to this CPU architecture and excluded from Git. To rebuild it explicitly after changing the compiler stage or base packages, run the following from the repository root.

```sh
docker build --target binaries --output type=local,dest=.renderer .
sh session.sh omarchy
```

## Keyboard

Click inside the stream first. Alt is Option on a Mac. Some shortcuts may be intercepted by the host browser.

| Keys | Action |
| --- | --- |
| Alt + Enter | Open Foot (xterm on i3) |
| Alt + B | Open the Chromium start page |
| Control + 1–9 or Alt + 1–9 | Switch workspace in Omarchy |
| Alt + Shift + 1–9 | Move window to workspace |
| Alt + arrows | Focus a neighboring window |
| Alt + F | Toggle fullscreen |
| Alt + Shift + Q | Close the focused window |

## Local state

The Compose volume `home` stores /config, including Chromium's profile. The shared folder is a separate read-write mount. The rest of the Mac home directory and Docker socket are not mounted as working directories. Run `docker compose down` to stop and remove the container while preserving the volume. Start it again with the command above.

Set WEBTOP_PORT or TZ in a local .env file to override port 3001 or America/Los_Angeles. Rerun the selected session command after changing desktop files. The Dockerfile pins the upstream image by digest, so update that digest deliberately to pick up browser and system patches.
