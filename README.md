# Islé

Islé is a Hyprland plugin that draws a floating, island-style title bar above
each floating window. The bar holds the app's icon, the window's title and three
buttons.

Version 1.2.

## What it does

- **Floating windows only.** A floating window gets a 24 px bar, 3 px above
  it. Tiled windows show no bar and reserve no space for one.
- **Buttons.** A left click runs a button's action when it is released over
  the button that was pressed. Pressing a button and releasing elsewhere does
  nothing.
  - **Minimize**: see below.
  - **Maximize**: maximizes the window. While it is maximized the button
    shows a restore icon, and a click restores it. Maximizing a filled window
    (see **Double click**) and restoring it returns it to the position and
    size it had before the fill.
  - **Close**: closes the window.
- **Dragging.** A left press on the title area focuses and raises the window
  and starts moving it. A maximized window is focused and raised, but does
  not move.
- **Double click.** Two left presses on the title area within 400 ms make
  the window fill its monitor's work area: the monitor minus the space panels
  reserve, with the bar and the window's border inside it. A second double
  click puts it back where it was.
  - Dragging a filled window shrinks it to its saved size when the pointer
    starts to move. A plain click leaves it filled.
  - If the window was moved or resized after the fill, a double click fills
    it again.
  - A double click does nothing on a maximized or fullscreen window.
  - A Wayland window with a maximum size is centred at that size. A window whose
    minimum size is larger than the work area is placed at its top-left
    corner, so the bar stays on screen.
- **Minimize.** The window is moved, without following it, to the special
  workspace `special:minimized`. It gets the tag
  `isle-minimized-from:<workspace>`, where `<workspace>` is Hyprland's
  addressable name of the workspace it came from. Any older
  `isle-minimized-from:` tags are removed first. Islé does not bring the
  window back: a script or shell can read the tag from `hyprctl clients -j`
  and move it.
- **App icon.** The app's icon sits at the left end of the bar, before the
  title. Islé looks for a desktop file named after the window's class and
  takes the icon it names from the `hicolor` icon directories, then from
  `pixmaps`. A window with no matching icon shows the NixOS logo. The icon is
  not drawn when the bar is too narrow.
- **Title.** The title is left-aligned between the app icon and
  Minimize. A title too long for the bar is cut with "…". It is not drawn when
  the bar is too narrow, and the buttons are not drawn when the bar is
  narrower than all three.
- **Colours.** The bar uses a base16 palette set in the Hyprland config (see
  Configuration). The bar of the focused window has a different background,
  and an unfocused window's icons and title are drawn at half opacity.
  Changes apply when the config reloads.

## Requirements

- Linux, and Nix with flakes.
- Hyprland v0.57.2, commit `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`, the
  revision `flake.lock` pins.

A plugin must be built against the headers of the exact Hyprland it is loaded
into. On load, Islé compares the running Hyprland's hash with the one its
headers were built from. If they differ, it shows "[Islé] Hyprland Version
Mismatch" and does not load.

## Building

```sh
nix develop
meson setup build
ninja -C build
```

This writes `build/libislé.so`.

`nix build` builds the same plugin as a package, at `result/lib/libislé.so`.

## Loading

Load it into the running Hyprland with an absolute path:

```sh
hyprctl plugin load "$PWD/build/libislé.so"
```

Unload it with `hyprctl plugin unload` and the same path.

To load it at every start, add this to the Hyprland config:

```lua
hl.plugin.load("/absolute/path/to/libislé.so")
```

Only windows opened after the plugin loads get a bar.

## Configuration

**Palette.** Islé registers 16 colours, `plugin:isle:base00` to
`plugin:isle:base0F`. The bar uses four of them:

| Value | Used for | Default |
|---|---|---|
| `base00` | background of an unfocused window's bar | `0xFF181818` |
| `base01` | background of the focused window's bar | `0xFF282828` |
| `base05` | button icons, title, and the highlight of a hovered or pressed button | `0xFFD8D8D8` |
| `base08` | highlight of a hovered or pressed Close button | `0xFFAB4642` |

The other defaults are in `src/theme.cpp`.

The values exist only while the plugin is loaded, so guard the block that
sets them:

```lua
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
```

Check a value with `hyprctl getoption plugin:isle:base01`.

**Hiding the bar on some windows.** A floating window tagged
`no-isle-decorations` gets no bar, as if it were tiled. This suits apps that
draw their own title bar. Tag them with a window rule:

```lua
hl.window_rule({
  name  = "no-isle-bar",
  match = { class = "<app class>" },
  tag   = "+no-isle-decorations",
})
```

## Trying it in a nested Hyprland

Build as above, then, from a running Hyprland session, in the repository root:

```sh
nix develop -c scripts/nested-hyprland.sh        # prints "pid: <pid>"
hyprctl instances                                # find the nested <instance>
hyprctl -i <instance> plugin load "$PWD/build/libislé.so"
```

- The nested Hyprland is a debug build of the same revision. It is not in
  any binary cache, so the first run builds it.
- It uses `test/hyprland.lua`, which starts `ghostty`; it must be on your
  `PATH`. `ALT + Return` opens a terminal, `ALT + Q` closes a window and
  `ALT + Escape` exits.
- The terminal opened at start has no bar, because it predates the plugin.
  Open a new one after loading.
- The layout is `scrolling`, so windows open tiled. Float the active one
  with:
  ```sh
  hyprctl -i <instance> eval 'hl.dispatch(hl.dsp.window.float({ action = "toggle" }))'
  ```
- After it exits, a second `Hyprland` process can be left behind and need
  `kill -9`.

## Known limits

- Windows open before the plugin loads never get a bar.
- Window groups were not designed or tested.
- After a change to `misc:font_family`, a title keeps the old font until the
  title, the monitor scale or the palette changes.
- A `no-isle-decorations` tag added or removed while the window is hidden,
  for example on another workspace, takes effect at its next resize or float
  toggle.
- A double click is judged by time alone. A title press, a click inside the
  window, then a title press within 400 ms still counts.
- A virtual pointer that reports time 0 for every event turns every second
  title press into a double click.
- With `misc:float_force_onscreen = 2`, the fill is offset by the gap, and
  a window larger than the work area can be pushed so its bar is above the
  screen.
- Minimize removes at most 8 old `isle-minimized-from:` tags.

## Contributing

Read `AGENTS.md` first: it sets the code style, the build and the commit
rules.

## Credits

The NixOS logo in `src/nixos_logo_32.png` is from
[nixos-artwork](https://github.com/NixOS/nixos-artwork), licensed under
[CC BY 4.0](https://creativecommons.org/licenses/by/4.0/).
