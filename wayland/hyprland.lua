hl.monitor({ output = "", mode = "preferred", position = "auto", scale = tonumber(os.getenv("WEBTOP_SCALE")) or 1 })
hl.config({
    -- Keep frames flowing after the final keystroke on the nested SHM backend.
    debug = { vfr = false },
    -- Composite the cursor into the stream instead of exporting an empty cursor buffer.
    cursor = { no_hardware_cursors = 1 },
    general = {
        border_size = 2, gaps_in = 4, gaps_out = 8,
        col = { active_border = "rgb(7aa2f7)", inactive_border = "rgb(303649)" }
    },
    decoration = { rounding = 5, blur = { enabled = false }, shadow = { enabled = false } },
    animations = { enabled = false },
    misc = {
        disable_hyprland_logo = true, disable_splash_rendering = true,
        disable_watchdog_warning = true, background_color = "rgb(171922)"
    },
    ecosystem = { no_update_news = true, no_donation_nag = true }
})
hl.on("hyprland.start", function()
    hl.exec_cmd("qs -p /opt/webtop/shell.qml")
    hl.exec_cmd("bash /opt/webtop/launch.sh")
end)
hl.bind("ALT + Return", hl.dsp.exec_cmd("foot"), { description = "Terminal" })
hl.bind("ALT + B", hl.dsp.exec_cmd("bash /opt/webtop/launch.sh"), { description = "Browser" })
hl.bind("ALT + SHIFT + Q", hl.dsp.window.close(), { description = "Close window" })
hl.bind("ALT + W", hl.dsp.window.close(), { description = "Close window" })
hl.bind("ALT + F", hl.dsp.window.fullscreen(), { description = "Fullscreen" })
hl.bind("ALT + V", hl.dsp.window.float({ action = "toggle" }), { description = "Toggle floating window" })
for _, dir in ipairs({"left", "right", "up", "down"}) do
    hl.bind("ALT + " .. dir, hl.dsp.focus({direction = dir}), { description = "Focus window " .. dir })
end
for i = 1, 9 do
    hl.bind("ALT + " .. i, hl.dsp.focus({workspace = i}), { description = "Switch to workspace " .. i })
    hl.bind("ALT + SHIFT + " .. i, hl.dsp.window.move({workspace = i}), { description = "Move window to workspace " .. i })
end
