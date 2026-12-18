
-- Browser-friendly equivalents of Omarchy's Super shortcuts.
hl.bind("ALT + Space", hl.dsp.exec_cmd("omarchy-menu toggle root"))
hl.bind("ALT + SHIFT + Space", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"))
hl.bind("ALT + T", hl.dsp.exec_cmd("webtop-themes"))
hl.bind("ALT + K", hl.dsp.exec_cmd("webtop-keys"))
hl.bind("ALT + D", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"))
dofile(os.getenv("HOME") .. "/.local/state/omarchy/current/theme/hyprland.lua")
-- Printable Option chords can become special characters in macOS browsers.
hl.bind("CTRL + Space", hl.dsp.exec_cmd("omarchy-menu toggle root"))
hl.bind("F2", hl.dsp.exec_cmd("omarchy-menu toggle root"))
hl.bind("F3", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"))
hl.bind("F4", hl.dsp.exec_cmd("webtop-themes"))
