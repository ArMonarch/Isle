local terminal = "ghostty --gtk-single-instance=false"

hl.monitor({ output = "", mode = "preferred", position = "auto", scale = 1 })

hl.config({
  general = { layout = "scrolling" },
  misc = { force_default_wallpaper = 0, disable_hyprland_logo = true },
})

if hl.get_config("plugin.isle.base00") ~= nil then
  hl.config({
    plugin = {
      isle = {
        base01 = "0xff3c3836",
        base05 = "0xffd5c4a1",
      },
    },
  })
end

hl.on("hyprland.start", function()
  hl.exec_cmd(terminal)
end)

hl.bind("ALT + Return", hl.dsp.exec_cmd(terminal))
hl.bind("ALT + Q", hl.dsp.window.close())
hl.bind("ALT + Escape", hl.dsp.exit())
