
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

-- The official bar dispatches o.workspaces.focus(slot, monitorName).
-- Webtop has one nested monitor, so each slot maps to its numeric workspace.
o = o or {}
o.workspaces = o.workspaces or {}
function o.workspaces.focus(slot, monitorName)
    return hl.dsp.focus({ workspace = slot })
end

-- Repaint the whole monitor on damage. Nested SHM buffers may contain
-- older frames outside a partial redraw.
hl.config({ debug = { damage_tracking = 1 } })

-- Some Mac browser sessions send Option+digit as plain text.
for i = 1, 9 do
    hl.bind("CTRL + " .. i, hl.dsp.focus({ workspace = i }))
end

-- Keep navigation available when the browser consumes Option shortcuts.
for i = 1, 9 do
    hl.bind("CTRL + SHIFT + " .. i, hl.dsp.window.move({ workspace = i }))
end
hl.bind("F6", hl.dsp.exec_cmd("omarchy-menu-clipboard"))
hl.bind("F7", hl.dsp.exec_cmd("omarchy-shell notifications showHistory"))
hl.bind("SHIFT + F7", hl.dsp.exec_cmd("omarchy-shell notifications dismissAll"))
hl.bind("F8", hl.dsp.exec_cmd("omarchy-capture-screenshot region"))
hl.bind("F9", hl.dsp.exec_cmd("omarchy-capture-screenshot fullscreen"))
hl.bind("SHIFT + F8", hl.dsp.exec_cmd("omarchy-capture-screenshot region copy"))
hl.bind("SHIFT + F9", hl.dsp.exec_cmd("omarchy-capture-screenshot fullscreen copy"))
hl.bind("F10", hl.dsp.exec_cmd("thunar /shared"))
hl.bind("F5", hl.dsp.exec_cmd("webtop-wallpaper open"))
hl.bind("SHIFT + F4", hl.dsp.exec_cmd("webtop-wallpaper open"))
