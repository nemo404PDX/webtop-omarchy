# webtop-omarchy

An Omarchy-inspired Arch Linux ARM desktop for Apple Silicon. Hyprland runs nested under Selkies in [LinuxServer Webtop](https://docs.linuxserver.io/images/docker-webtop/). A small custom Quickshell panel provides workspace selection, a clock and buttons for Foot and Chromium. Upstream Omarchy's shell, menus, apps and update system are still separate work.

## Run

On macOS with Docker Desktop running, run this from the repository root.

```sh
sh setup.sh
```

The first Hyprland build compiles C++ in Docker and can take several minutes. Allow about 5 GiB of Docker memory and 10 GiB of free disk. For a quicker first run, use `WEBTOP_SESSION=sway sh setup.sh`.

Approve the HTTPS trust prompt after checking the printed certificate name. The script creates a local certificate on first run, adds its root to your login Keychain for SSL, starts Compose and checks both URLs. Re-running it reuses the certificate. No Homebrew packages are required.

Open [localhost](https://localhost:3001/) or [127.0.0.1](https://127.0.0.1:3001/). Restart your browser if it has cached a warning. Firefox should have automatic trust of third-party OS roots enabled in Privacy & Security. Run `sh check.sh` after startup to check both URLs against the project root and list Chromium windows.

Caddy publishes only the loopback port and proxies HTTP and WebSockets to desktop:3000 on the shared Compose network. The desktop has no published ports. Only Caddy mounts the server key, read-only. The one-use signing key is discarded after issuance. Keep .tls private and generate fresh files per machine.

The certificate lasts 365 days. For renewal, remove the old root trust, move the old files aside, then run setup again.

```sh
security remove-trusted-cert .tls/root.pem
mv .tls ".tls-$(date +%s)"
sh setup.sh
```

Remove any obsolete Webtop Omarchy Local certificate from the login Keychain using Keychain Access. On other platforms, use `sh setup-tls.sh` with OpenSSL 3, trust .tls/root.pem using your OS certificate settings and run `sh session.sh hyprland`.

Keep the port on loopback. Anyone with access can control the desktop without a password. Chromium runs with its browser sandbox disabled and basic password storage in all three sessions. Avoid sensitive logins and untrusted sites.

## Change session

Save your work first. Switching sessions recreates the desktop and closes its windows. All three share the same home volume. The selection applies to that invocation. Plain Compose builds and setup default to Hyprland.

| Command | Session |
| --- | --- |
| `sh session.sh hyprland` | Software-rendered Hyprland on Wayland |
| `sh session.sh sway` | Sway on Wayland with the same panel |
| `sh session.sh i3` | Original i3 on X11 |
| `sh check.sh` | Check TLS and the running desktop with Chromium open |

To test a separate profile, use `COMPOSE_PROJECT_NAME=wo-trial WEBTOP_PORT=3443 sh session.sh sway`. Stop that session with `docker compose -p wo-trial down`.

## Graphics and rebuilds

The stock Arch ARM Hyprland package needs a graphics buffer allocator unavailable on this Docker Desktop VM. The build uses Hyprland 0.56.1 and Aquamarine 0.14.0 with [third-party shared-memory and surfaceless EGL patches](https://github.com/BlackFireAlex/omarchy-android/tree/0f4cee8336559f2bd54d805ccd44b68ff4d8658e/patches). Only those two patches are applied. Source revisions and patch hashes live in `wayland/compile.sh`. The package repositories still roll forward, so rebuild and test when updating dependencies.

The runtime uses /opt/sw for the custom binaries, Mesa llvmpipe for CPU rendering and Selkies CSS scaling to avoid double scaling on Retina. Hyprland composites the cursor into the stream and keeps variable frame scheduling off so the last keystroke is displayed. Blur, shadows and animations are disabled. On slower hosts, reduce the browser window size. Use WEBTOP_SCALE=1 unless you need larger Hyprland controls.

The generated .renderer directory is local to this CPU architecture and excluded from Git. To rebuild it explicitly after changing the compiler stage or base packages, run the following from the repository root.

```sh
docker build --target binaries --output type=local,dest=.renderer .
sh session.sh hyprland
```

## Keyboard

Click inside the stream first. Alt is Option on a Mac. Some shortcuts may be intercepted by the host browser.

| Keys | Action |
| --- | --- |
| Alt + Enter | Open Foot (xterm on i3) |
| Alt + B | Open the Chromium start page |
| Alt + 1–9 | Switch workspace |
| Alt + Shift + 1–9 | Move window to workspace |
| Alt + arrows | Focus a neighboring window |
| Alt + F | Toggle fullscreen |
| Alt + Shift + Q | Close the focused window |

## Local state

The Compose volume `home` stores /config, including Chromium's profile. No Mac home directory or Docker socket is mounted. Run `docker compose down` to stop and remove the container while preserving the volume. Start it again with the command above.

Set WEBTOP_PORT or TZ in a local .env file to override port 3001 or America/Los_Angeles. Rerun the selected session command after changing desktop files. The Dockerfile pins the upstream image by digest, so update that digest deliberately to pick up browser and system patches.
