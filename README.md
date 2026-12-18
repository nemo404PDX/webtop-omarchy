# webtop-omarchy

A local, Omarchy-inspired Arch Linux desktop for Apple Silicon. This first version runs i3 on X11 and streams it through Selkies. It uses [LinuxServer Webtop](https://docs.linuxserver.io/images/docker-webtop/). Hyprland and Quickshell are still experimental goals.

## Run

With Docker Desktop running, use this directory as your working directory.

```sh
docker compose up -d --build
```

Open [the desktop](https://127.0.0.1:3001/) and expect a self-signed certificate warning. Chromium starts inside the session. Run `sh check.sh` once startup finishes to check HTTPS and list Chromium windows.

Keep the port on loopback. Anyone with access can control the desktop without a password. The upstream Chromium launcher disables sandboxing and uses basic password storage. Avoid sensitive logins and untrusted sites.

## Keyboard

Click inside the stream first. Alt is Option on a Mac. Some shortcuts may be intercepted by the host browser.

| Keys | Action |
| --- | --- |
| Alt + Enter | Open xterm |
| Alt + B | Open the Chromium start page |
| Alt + 1–9 | Switch workspace |
| Alt + Shift + 1–9 | Move window to workspace |
| Alt + arrows | Focus a neighboring window |
| Alt + F | Toggle fullscreen |
| Alt + Shift + Q | Close the focused window |

## Local state

The Compose volume `home` stores /config, including Chromium's profile. No Mac home directory or Docker socket is mounted. Run `docker compose down` to stop and remove the container while preserving the volume. Start it again with the command above.

Set WEBTOP_PORT or TZ in a local .env file to override port 3001 or America/Los_Angeles. Rebuild after editing i3.conf or start.html. The Dockerfile pins the upstream image by digest, so update that digest deliberately to pick up browser and system patches.
