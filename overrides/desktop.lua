
-- Load upstream workspace layout helpers, but not bare-metal startup hooks.
dofile((os.getenv("OMARCHY_PATH") or "/opt/omarchy") .. "/default/hypr/bootstrap.lua")
require("default.hypr.helpers")

-- Browser-friendly equivalents of Omarchy's Super shortcuts.
hl.bind("ALT + Space", hl.dsp.exec_cmd("omarchy-menu toggle root"), { description = "Omarchy menu" })
hl.bind("ALT + SHIFT + Space", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"), { description = "Apps" })
hl.bind("ALT + T", hl.dsp.exec_cmd("webtop-themes"), { description = "Themes" })
o.bind("ALT + K", "Keyboard shortcuts", "omarchy-menu-keybindings")
o.bind("SUPER + K", "Keyboard shortcuts", "omarchy-menu-keybindings")
hl.bind("ALT + D", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"), { description = "Apps" })
dofile(os.getenv("HOME") .. "/.local/state/omarchy/current/theme/hyprland.lua")
-- Printable Option chords can become special characters in macOS browsers.
hl.bind("CTRL + Space", hl.dsp.exec_cmd("omarchy-menu toggle root"), { description = "Omarchy menu" })
hl.bind("CTRL + SHIFT + Q", hl.dsp.window.close(), { description = "Close window" })
hl.bind("F2", hl.dsp.exec_cmd("omarchy-menu toggle root"), { description = "Omarchy menu" })
hl.bind("F3", hl.dsp.exec_cmd("omarchy-shell omarchy.dock apps"), { description = "Apps" })
hl.bind("F4", hl.dsp.exec_cmd("webtop-themes"), { description = "Themes" })

-- The official bar dispatches o.workspaces.focus(slot, monitorName).
-- Webtop has one nested monitor, so each slot maps to its numeric workspace.
o = o or {}
o.workspaces = o.workspaces or {}
function o.workspaces.focus(slot, monitorName)
    return hl.dsp.focus({ workspace = slot })
end

-- Keep continuous scheduling for typing. Full redraws are a fallback for
-- hosts where partial redraws leave stale pixels in shared memory.
local full = io.open(os.getenv("HOME") .. "/.config/omarchy/webtop-full-redraw", "r")
hl.config({ debug = { damage_tracking = full and 1 or 2 } })
if full then full:close() end

-- Some Mac browser sessions send Option+digit as plain text.
for i = 1, 9 do
    o.bind("CTRL + " .. i, "Switch to workspace " .. i, hl.dsp.focus({ workspace = i }))
end

-- Keep navigation available when the browser consumes Option shortcuts.
for i = 1, 9 do
    o.bind("CTRL + SHIFT + " .. i, "Move window to workspace " .. i, hl.dsp.window.move({ workspace = i }))
end
hl.bind("F6", hl.dsp.exec_cmd("omarchy-menu-clipboard"), { description = "Clipboard history" })
hl.bind("F7", hl.dsp.exec_cmd("omarchy-shell notifications showHistory"), { description = "Notification history" })
hl.bind("SHIFT + F7", hl.dsp.exec_cmd("omarchy-shell notifications dismissAll"), { description = "Dismiss notifications" })
hl.bind("F8", hl.dsp.exec_cmd("omarchy-capture-screenshot region"), { description = "Capture region" })
hl.bind("F9", hl.dsp.exec_cmd("omarchy-capture-screenshot fullscreen"), { description = "Capture screen" })
hl.bind("SHIFT + F8", hl.dsp.exec_cmd("omarchy-capture-screenshot region copy"), { description = "Copy region" })
hl.bind("SHIFT + F9", hl.dsp.exec_cmd("omarchy-capture-screenshot fullscreen copy"), { description = "Copy screen" })
hl.bind("F10", hl.dsp.exec_cmd("folio /shared"), { description = "Open Mac Shared" })
hl.bind("F5", hl.dsp.exec_cmd("webtop-wallpaper open"), { description = "Wallpaper" })
hl.bind("SHIFT + F4", hl.dsp.exec_cmd("webtop-wallpaper open"), { description = "Wallpaper" })

-- Open About above the current workspace without retiling its windows.
o.window("org.omarchy.about", { float = true, center = true, size = { 660, 320 } })

-- Match the native Qt applications to Omarchy’s generated palette.
hl.env("QT_QPA_PLATFORMTHEME", "qtengine")
hl.env("XDG_CURRENT_DESKTOP", "Hyprland")
hl.env("XDG_SESSION_DESKTOP", "Hyprland")
hl.env("XDG_SESSION_TYPE", "wayland")
hl.on("hyprland.start", function()
    hl.exec_cmd("webtop-session-portals")
end)

-- Match the upstream floating preview and media-viewer windows.
o.window("folio-preview", { float = true })
o.window("folio-chooser", { float = true, center = true, size = { 875, 600 } })
o.window("omaview", { float = true, center = true })
o.window("omacalc", { float = true, center = true })

-- Native workspace modes and their persisted per-workspace selections.
require("default.hypr.workspace-layouts")

-- The same actions as Omarchy, using both the native Super chord and the
-- existing browser-friendly Option chord wherever the latter is free.
local function both(chord, description, dispatcher, options)
    o.bind("SUPER + " .. chord, description, dispatcher, options)
    o.bind("ALT + " .. chord, description, dispatcher, options)
end

both("J", "Toggle window split", hl.dsp.layout("togglesplit"))
both("M", "Minimize window to the dock", "omarchy-hyprland-window-minimize")
both("S", "Toggle scratchpad", hl.dsp.workspace.toggle_special("scratchpad"))
o.bind("SUPER + ALT + S", "Move window to scratchpad", hl.dsp.window.move({ workspace = "special:scratchpad", follow = false }))
o.bind("ALT + SHIFT + S", "Move window to scratchpad", hl.dsp.window.move({ workspace = "special:scratchpad", follow = false }))
both("L", "Cycle workspace layout", "omarchy-hyprland-workspace-layout-toggle")
o.bind("SUPER + ALT + L", "Cycle workspace layout back", "omarchy-hyprland-workspace-layout-toggle back")
o.bind("ALT + SHIFT + L", "Cycle workspace layout back", "omarchy-hyprland-workspace-layout-toggle back")
both("G", "Toggle window grouping", hl.dsp.group.toggle())
both("O", "Pop out window", "omarchy-hyprland-window-pop")
both("CTRL + F", "Tiled fullscreen", "omarchy-hyprland-window-tiled-fullscreen-toggle")
o.bind("SUPER + ALT + F", "Maximize window", hl.dsp.window.fullscreen({ mode = "maximized" }))
o.bind("ALT + SHIFT + F", "Maximize window", hl.dsp.window.fullscreen({ mode = "maximized" }))
o.bind("SUPER + SHIFT + F", "Open Files", "folio")
o.bind("SUPER + RETURN", "Terminal", "foot")
o.bind("SUPER + SHIFT + RETURN", "Browser", "bash /opt/webtop/launch.sh")
o.bind("SUPER + SHIFT + B", "Browser", "bash /opt/webtop/launch.sh")
o.bind("SUPER + T", "Toggle floating window", hl.dsp.window.float({ action = "toggle" }))
o.bind("SUPER + W", "Close window", hl.dsp.window.close())
o.bind("SUPER + Q", "Close window", hl.dsp.window.close())
o.bind("SUPER + F", "Fullscreen", hl.dsp.window.fullscreen({ mode = "fullscreen" }))
o.bind("SUPER + TAB", "Next workspace", hl.dsp.focus({ workspace = "m+1" }))
o.bind("SUPER + SHIFT + TAB", "Previous workspace", hl.dsp.focus({ workspace = "m-1" }))
o.bind("ALT + TAB", "Focus next window", hl.dsp.window.cycle_next())
o.bind("ALT + SHIFT + TAB", "Lower active window", hl.dsp.window.alter_zorder({ mode = "bottom" }))
o.bind("ALT + SHIFT + TAB", "Focus previous window", hl.dsp.window.cycle_next({ next = false }))
o.bind("ALT + TAB", "Reveal active window", hl.dsp.window.bring_to_top())
for _, dir in ipairs({"left", "right", "up", "down"}) do
    local short = dir:sub(1, 1)
    both("SHIFT + " .. dir, "Swap window " .. dir, hl.dsp.window.swap({ direction = short }))
    o.bind("SUPER + " .. dir, "Focus window " .. dir, hl.dsp.focus({ direction = short }))
end
for i = 1, 10 do
    local key = tostring(i % 10)
    o.bind("SUPER + " .. key, "Switch to workspace " .. i, hl.dsp.focus({ workspace = i }))
    o.bind("SUPER + SHIFT + " .. key, "Move window to workspace " .. i, hl.dsp.window.move({ workspace = i }))
end
-- Omarchy's tenth workspace is 0, in addition to Webtop's 1–9 bindings.
for _, mod in ipairs({"ALT", "CTRL"}) do
    o.bind(mod .. " + 0", "Switch to workspace 10", hl.dsp.focus({ workspace = 10 }))
    o.bind(mod .. " + SHIFT + 0", "Move window to workspace 10", hl.dsp.window.move({ workspace = 10 }))
end
both("code:20", "Expand window left", hl.dsp.window.resize({ x = -100, y = 0, relative = true }))
both("code:21", "Shrink window left", hl.dsp.window.resize({ x = 100, y = 0, relative = true }))
both("SHIFT + code:20", "Shrink window up", hl.dsp.window.resize({ x = 0, y = -100, relative = true }))
both("SHIFT + code:21", "Expand window down", hl.dsp.window.resize({ x = 0, y = 100, relative = true }))
both("mouse:272", "Drag window", hl.dsp.window.drag(), { mouse = true })
both("mouse:273", "Resize window", hl.dsp.window.resize(), { mouse = true })

o.bind("SUPER + ALT + G", "Move window out of group", hl.dsp.window.move({ out_of_group = true }))
o.bind("ALT + SHIFT + G", "Move window out of group", hl.dsp.window.move({ out_of_group = true }))
for _, direction in ipairs({"left", "right", "up", "down"}) do
    local short = direction:sub(1, 1)
    o.bind("SUPER + ALT + " .. direction, "Move window into group " .. direction, hl.dsp.window.move({ into_group = short }))
end
o.bind("SUPER + ALT + TAB", "Next window in group", hl.dsp.group.next())
o.bind("SUPER + ALT + SHIFT + TAB", "Previous window in group", hl.dsp.group.prev())

o.bind("SUPER + SHIFT + Q", "Calculator", "omacalc")
o.bind("SUPER + SHIFT + W", "Omawrite", "omawrite")
o.bind("ALT + SHIFT + W", "Omawrite", "omawrite")
o.bind("SUPER + SHIFT + N", "Editor", "omarchy-launch-editor")
o.bind("ALT + SHIFT + N", "Editor", "omarchy-launch-editor")
-- The nested Wayland backend can change output geometry without arranging
-- the shell layers (observed on height-only browser resizes). Only repair
-- a settled resize whose background still has the old logical dimensions.
do
    local last, pending = nil, false
    hl.timer(function()
        local mon = hl.get_monitors()[1]
        if not mon then last, pending = nil, false; return end
        local w, h = math.floor(mon.width / mon.scale + 0.5), math.floor(mon.height / mon.scale + 0.5)
        local geometry = w .. "x" .. h
        if geometry ~= last then
            pending = last ~= nil
            last = geometry
            return
        end
        if not pending then return end
        pending = false
        for _, layer in ipairs(hl.get_layers()) do
            if layer.namespace == "omarchy-background" and layer.monitor == mon and layer.mapped
                and (layer.w ~= w or layer.h ~= h) then
                hl.exec_cmd("hyprctl reload")
                return
            end
        end
    end, { timeout = 400, type = "repeat" })
end


-- Native capture and annotation; browser equivalents avoid macOS Print Screen.
require("default.hypr.apps.screenshot-selection")
hl.curve("easeOutQuint", { type = "bezier", points = { { 0.23, 1 }, { 0.32, 1 } } })
require("default.hypr.qconsole")
o.bind("SUPER + code:49", "Toggle Quake console", hl.dsp.workspace.toggle_special("qconsole"))
o.bind("ALT + code:49", "Toggle Quake console", hl.dsp.workspace.toggle_special("qconsole"))
o.bind("SUPER + SHIFT + code:49", "Move window to Quake console", hl.dsp.window.move({ workspace = "special:qconsole", follow = false }))
o.bind("ALT + SHIFT + code:49", "Move window to Quake console", hl.dsp.window.move({ workspace = "special:qconsole", follow = false }))
o.bind("PRINT", "Screenshot and annotate", "omarchy-capture-screenshot")
o.bind("SUPER + PRINT", "Color picker", "hyprpicker -a")
o.bind("SUPER + CTRL + PRINT", "Copy text from screenshot", "omarchy-capture-text")
o.bind("ALT + PRINT", "Start or stop screen recording", "omarchy-capture-screenrecording")
o.bind("CTRL + F8", "Copy text from screenshot", "omarchy-capture-text")
o.bind("CTRL + F9", "Pick a color", "hyprpicker -a")
o.bind("SHIFT + F10", "Start or stop screen recording", "omarchy-capture-screenrecording --fullscreen")
