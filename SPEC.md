# SPEC: Islé app icon in the title bar

Baseline: commit `8840f2c` (v1.2). Hyprland revision: `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`. The spec for the maximized and filled window fixes (T16–T18) is in the git stash "SPEC and PLAN for T16-T18"; it was never committed.

## Goal

1. Show the window's app icon at the left end of the title bar, before the title.
2. Keep every icon texture at one size and let the GPU scale it for each monitor. This also replaces the four-size cache the button icons use today.

## Terms

- **Button icons:** the four built-in shapes in `src/icons.hpp` (Minimize, Maximize, Close, Restore).
- **App icon:** the image an app ships for itself, found through its desktop file and the icon directories.
- **Window class:** Hyprland's `w->metadata().appID()`, the `class` shown by `hyprctl clients`.
- **Data dirs:** `$XDG_DATA_HOME` (or `$HOME/.local/share` when unset), then every entry of `$XDG_DATA_DIRS` (or `/usr/local/share:/usr/share` when unset), in that order.
- **Texture size:** the one pixel size every icon texture is rendered at: `ICON_TEXTURE_PIXEL_SIZE = 32`, twice the 16 px logical icon size.

## Context

Verified by reading the source and the system, not by running the feature:

- **Button icons today** (`src/main.cpp:307-421`): each shape is rendered with cairo at the exact pixel size a monitor needs, and up to four sizes per icon are kept, replacing the least recently used.
- **Drawing** (`draw`, `:555-607`): an icon is a `CTexPassElement` whose box is `round(ICON_SIZE * scale)` pixels square. The texture is stretched to the box, so a texture of another size already draws correctly. Textures use linear filtering (`render/Texture.hpp:53-54`); whether they have mipmaps was not found.
- **Hyprland has no app icon lookup.** Nothing in the locked source resolves a class to an icon.
- **Image loading:** `Hyprgraphics::CImage(path, size)` (`hyprgraphics/image/Image.hpp`) loads PNG and SVG (and others) and gives a cairo surface through `cairoSurface()->cairo()`. The size argument is used for SVG only. `g_pHyprRenderer->createTexture(cairo_surface_t *)` is what the button icons already use.
- **Build:** `hyprgraphics` is already in the flake's `buildInputs`, but `meson.build` depends only on `hyprland`. Hyprland's pkg-config file does not list hyprgraphics among the requirements seen, so it needs its own `dependency('hyprgraphics')`.
- **Events:** `Event::bus()->m_events.window.class_` fires when a window's class changes (`Window.cpp:934`).
- **This system** (NixOS):
  - desktop files are in `/run/current-system/sw/share/applications` and `/etc/profiles/per-user/<user>/share/applications`, both on `$XDG_DATA_DIRS`;
  - the running windows have classes `com.mitchellh.ghostty`, `dev.zed.Zed`, `google-chrome`, `herdr-app`, `org.qbittorrent.qBittorrent`, `proton.vpn.app.gtk`, and each has a desktop file named `<class>.desktop`;
  - app icons are under `icons/hicolor/<size>/apps/` as PNG, for example `32x32/apps/google-chrome.png` and `32x32@2/apps/com.mitchellh.ghostty.png`. Ghostty was seen only in `@2` directories and `1024x1024`;
  - the other icon themes installed are cursor or GTK themes, not app icon themes.

## In scope

- One texture per button icon (R1).
- Finding an app icon file from a window class (R2).
- Loading it into one texture per window class, shared by all windows of that class (R3).
- Drawing it and moving the title to make room (R4).
- README (R5).

## Out of scope

- Icon themes other than `hicolor`, and a config value to pick one. See open question 2.
- Parsing `index.theme`. The lookup uses a fixed list of size directories.
- Matching a window to a desktop file by `StartupWMClass`.
- Re-rendering for a monitor scale above 2. See Risks.
- Reloading icons when desktop or icon files change on disk. A plugin reload picks them up.
- Any input on the icon: a press on it is a press on the title area, as today.
- The version number.

## Requirements

### R1. One texture per button icon

- Render each button icon once at `ICON_TEXTURE_PIXEL_SIZE` and use that texture on every monitor.
- Remove the four-size cache: `ICON_TEXTURE_SIZES_PER_ICON`, `struct IsleIconTexture`, `isle_icon_texture_use_count` and the least-recently-used replacement. What remains is one texture slot per `IsleIcon`.
- The draw box stays `round(ICON_SIZE * scale)` pixels, so the icon keeps its size on screen.
- A palette change still releases the button textures, as today.

### R2. Find the icon file for a window class

A plain procedure with no Hyprland types: given a window class, it writes the icon file's path into a caller's buffer and reports whether it found one.

Simplified at the owner's request after T20's first version; this is what the code does.

1. **Class.** An empty class, one of 255 characters or more, or one containing `/` gets no file.
2. **Desktop file.** Try `applications/<class>.desktop` in the data dirs, then the same with the class in lower case. There is no `StartupWMClass` scan.
3. **Icon name.** The first whole line of that file that starts with `Icon=`, with spaces around the value dropped. A line too long for the read buffer is skipped. With no desktop file, or no such line, the class itself is the icon name.
4. **Absolute path.** If the icon name starts with `/`, that is the file. Any other icon name containing `/` gets no file.
5. **Icon directories.** Otherwise, for each size in this order, try `icons/hicolor/<size>/apps/<name>.png` and then `.svg` in the data dirs: `32x32`, `16x16@2`, `48x48`, `64x64`, `32x32@2`, `128x128`, `256x256`, `scalable`, `512x512`, `128x128@2`, `256x256@2`, `1024x1024`. Then `pixmaps/<name>.png` and `.svg`. The size is the outer loop, so the best size wins over the first data dir.
6. **Regular files only.** A candidate counts only if it exists and is a regular file, so `/dev/null` or a directory is never returned.
7. Nothing found means the fallback icon (R3).

Fixed-size buffers, no allocation, and a path that does not fit a buffer is skipped.

### R3. One texture per window class

- **Fallback icon:** the NixOS logo as a 32x32 PNG, embedded in the plugin binary and loaded into one texture that stays for the plugin's lifetime. It is used for every class with no icon file, and for a file that fails to load. So a bar always has an icon.
  - The owner asked for it to be loaded when the plugin starts. If creating a texture in `PLUGIN_INIT` does not work (the button textures are only ever created inside `draw`), it is created on the first draw and kept.
  - The image is the system's `hicolor/32x32/apps/nix-snowflake.png`, copied into the repo. The NixOS logo is licensed CC BY 4.0; the README credits it.
- A fixed table of `APP_ICON_CACHE_SIZE = 32` entries: the window class, its texture, and a use counter. A class with no icon file is stored too, pointing at the fallback texture, so the disk is searched once per class.
- A full table replaces the least recently used entry.
- **Loading:** `Hyprgraphics::CImage` with the found path and the texture size, then the image is painted into a `ICON_TEXTURE_PIXEL_SIZE` square ARGB surface, scaled to fit with its aspect ratio kept and centred, and that surface becomes the texture. The fallback is loaded the same way from the embedded bytes.
- **Per window:** the decoration remembers its texture and that it has looked it up, so a frame costs one test. It forgets both when its window's class changes (`window.class_`), and looks up again on the next draw.
- The lookup runs on the first draw of a bar, as the button textures do. See Risks.
- `PLUGIN_EXIT` releases the table.

### R4. Draw the icon and move the title

- **Icon box:** `ICON_SIZE` square, `TITLE_PADDING` from the bar's left edge, centred vertically.
- **Shown when** the bar is at least `IsleTitleBarSlot_Count * BUTTON_SIZE + 2 * TITLE_PADDING + ICON_SIZE` wide. With the fallback there is always a texture, unless even the fallback failed to load.
- **Title:** when the icon is shown, the title box starts `ICON_SIZE + TITLE_PADDING` further right and is that much narrower. The title still needs `TITLE_MIN_WIDTH` to be drawn. With no icon shown the title is where it is today.
- **Look:** the image is drawn as it is, not tinted with a palette colour. It is dimmed by `INACTIVE_ICON_ALPHA` on an inactive window, like the button icons and the title.
- **Input:** unchanged. The icon is part of the title area for drags and double clicks.

### R5. README

Describe the app icon under "What it does": where it sits, that it comes from the app's desktop file and the `hicolor` icon directories, and that a window with no matching icon shows the NixOS logo. Credit the logo (CC BY 4.0).

## Constraints

- `AGENTS.md` in full: C-style C++, plain structs and free functions, no STL containers in Islé's own code, Hyprland and hyprgraphics types only at the boundary, no comments, procedures named for everything they do.
- `flake.lock` and `flake.nix` do not change.
- `werror` at warning level 2.
- No new build inputs. `hyprgraphics` is already one.

## Acceptance criteria

Agent-runnable:

- **AC1.** The build passes with no warnings.
- **AC2.** `flake.lock` is unchanged from `8840f2c`.
- **AC3.** No STL containers and no comments are added under `src`.
- **AC4.** `ICON_TEXTURE_SIZES_PER_ICON`, `IsleIconTexture` and `isle_icon_texture_use_count` are gone from `src`.
- **AC5.** The lookup procedure, compiled into a throwaway program outside the repo and run on this machine, returns an existing file for `com.mitchellh.ghostty`, `google-chrome`, `dev.zed.Zed` and `org.qbittorrent.qBittorrent`, and reports no icon for `no-such-app-class`.
- **AC6.** The plugin loads in the nested instance and a floating window opens with a bar, with no crash in the log.

Owner, by eye, in the nested instance:

- **AC7.** The three button icons look as before on the nested monitor. Say whether they look softer.
- **AC8.** A floating ghostty window shows the ghostty icon at the left of the bar, with the title after it.
- **AC9.** A second ghostty window shows the same icon.
- **AC10.** A window whose class has no icon file shows the NixOS logo.
- **AC11.** An inactive window's app icon is dimmed like its title.
- **AC12.** Narrowing a window: the title is cut with "…", then disappears, then the icon disappears, and the buttons stay until the bar is narrower than three buttons.
- **AC13.** A press on the icon drags the window, and a double click on it fills the window.
- **AC14.** On the owner's real monitors, after installing: the app icon and the button icons look right at each monitor's scale.

## Verification

- BUILD and STATIC as in `PLAN.md`.
- AC5 is the only automated check of the lookup. The repo has no test harness, and the throwaway program is not committed.
- Everything drawn needs the owner's eyes. The agent cannot see the nested instance.

## Relevant code

- `src/main.cpp:63-82`: the constants.
- `:134-145`: the title box and its room test.
- `:307-421`: button icon rendering and the four-size cache.
- `:468-700`: the decoration, its listeners and `draw`.
- `:816-864`: config reload, `PLUGIN_INIT`, `PLUGIN_EXIT`.
- `src/icons.hpp`: the button shapes.
- `meson.build`: the source list and dependencies.

## Decisions

- **One size, 32 px.** It is exact at scale 2 and a clean half at scale 1. The owner chose one size over exact rendering, knowing thin lines can look softer at scale 1.
- **Per class, not per window.** The owner first said one texture per window. Sharing by class was proposed and not objected to. See open question 1.
- **Lookup in plain C in its own file**, so it can be compiled and tested without Hyprland.
- **`hicolor` only.** On this system every app icon found is there.
- **Fallback image: the NixOS logo.** The owner chose it over showing no icon.
- **No `StartupWMClass` scan.** The owner asked for simpler lookup code. Every class seen on this system matches its desktop file's name, and a class that does not now gets the fallback.

## Open questions

1. **Per class or per window?** Assumed: one texture per window class, shared. If the owner wants one per window, R3's table goes away and each decoration loads its own.
2. **Icon theme.** Assumed: `hicolor` only, no config value. If the owner uses an app icon theme later, it needs a `plugin:isle:icon_theme` value and a second directory pass.
3. **"Removing the cache".** Read as: remove the four-size cache of the button icons. If it meant something else, R1 changes.
4. **Texture size 32.** A larger size (48 or 64) would be sharper above scale 2 but rougher at scale 1 if textures have no mipmaps.

## Risks

- **Softer button icons at scale 1.** A 32 px texture drawn at 16 px averages neighbouring texels, so one-pixel lines can turn grey. At fractional scales lines can come out uneven. AC7 and AC14 are the check.
- **Blurry above scale 2.** The texture is stretched there.
- **Disk access in `draw`.** The first bar of each class reads directories and a few small files during a frame. It happens once per class and was not measured. If it causes a visible hitch, move the lookup to the window-open listener.
- **Class does not match any desktop file.** Some apps use a class unrelated to their desktop file's name. Those show the NixOS logo.
- **First `Icon=` line.** The lookup no longer checks that the line is in the `[Desktop Entry]` group. That group comes first in a valid desktop file, so the first line is the right one.
- **SVG and odd PNGs.** `CImage` was not run from the plugin. A format it cannot read shows the fallback.
- **Embedding the PNG.** The plan is C++26 `#embed`, which was not tried with this compiler and meson. The alternative is a byte array in a header.
- **Texture at plugin start.** Not tried; see R3.
- **hyprgraphics linking.** `dependency('hyprgraphics')` was not tried in `meson.build`. Hyprland already loads the library, so only the link line is at stake.
- **Owner time.** Everything visible needs the owner.
