local terminal = "ghostty --gtk-single-instance=false"

hl.monitor({ output = "", mode = "preferred", position = "auto", scale = 1 })

hl.config({
  general = { layout = "scrolling" },
  misc = { force_default_wallpaper = 0, disable_hyprland_logo = true },
})

hl.on("hyprland.start", function()
  hl.exec_cmd(terminal)
end)

hl.bind("ALT + Return", hl.dsp.exec_cmd(terminal))
hl.bind("ALT + Q", hl.dsp.window.close())
hl.bind("ALT + Escape", hl.dsp.exit())
