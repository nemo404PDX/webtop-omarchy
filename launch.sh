#!/bin/bash
# Only this container owns the home volume. A previous session may have
# left links to its temporary Chromium socket after Docker stopped it.
if ! pgrep -x chromium >/dev/null; then
    for link in "$HOME"/.config/chromium/Singleton{Lock,Cookie,Socket}; do
        if [ -L "$link" ]; then unlink "$link"; fi
    done
fi
exec chromium --no-first-run --disable-session-crashed-bubble file:///opt/webtop/start.html
