# SPEC: Islé performance and behaviour pass

## Goal

Make Islé cheaper to run and fix its behaviour gaps without changing what it is. Islé is the floating, island-style title bar plugin for Hyprland that the owner runs daily through `../Nixify`.

The work has three parts:

- **Floating windows only.** Only floating windows carry an Islé decoration, with its listeners. Tiled windows carry nothing.
- **Fewer re-rasterizations.**
  - Title text is rasterized when the title, scale or palette changes. A resize re-rasterizes only while the title is truncated with "…".
  - Icons are cached per scale.
  - A palette change on config reload repaints the bars at once.
- **Restore from minimized.** A Lua function, `hl.plugin.isle.restore`, returns a minimized window to the workspace recorded in its tag. The owner's shell calls it over Hyprland IPC.

New features are not part of this spec.

## Context

**What exists today (v0.2, about 650 lines):**

- `src/main.cpp` holds the decoration, rendering, input and plugin entry points:
  - The `IsleTitleBarDecoration` class subclasses Hyprland's `IHyprWindowDecoration`.
  - Each instance owns two listeners: one on `Event::bus()->m_events.input.mouse.move`, used for hover highlighting, and one on `window.title`.
- `src/theme.cpp` holds 16 base16 colour config values, `plugin:isle:base00`–`base0F`.
- `src/icons.hpp` holds polygon icons rasterized with cairo.

**Behaviour today:**

- `add_isle_window_decoration_on_window_open` adds a decoration to **every** window on `window.open`, tiled ones included.
  - On tiled windows the decoration has zero extents and draws nothing.
  - Its mouse-move listener still runs on every pointer motion.
  - So each motion costs one Islé callback per open window.
- The bar has four slots: Mode (float toggle), Minimize, Maximize/Restore and Close. The title sits between Mode and Minimize.
- **Title texture.** Each decoration caches one title texture, keyed by font pixel size, max pixel width and colour.
  - The max width follows the bar width, so a floating resize calls `g_pHyprRenderer->renderText` (Pango) on every frame.
  - Pango adds the "…" itself, through `maxWidth`.
- **Icon cache.** `isle_icon_textures[IsleIcon_Count]` holds one entry per icon, keyed by pixel size and colour. If a window is drawn on two monitors with different scales, every frame re-rasterizes the icons.
- **Config reload.** The palette is refilled on `config.reloaded`, but nothing is damaged. Bars can show old colours until something else redraws them.
- **Minimize.**
  - The window moves to `special:minimized` and gets the tag `isle-minimized-from:<origin addressable name>`.
  - Nothing in Islé reads the tag. The owner's shell restores minimized windows using it.
  - Minimizing a window that already has a leftover origin tag adds a second one.

**Facts verified in Hyprland's source at the locked revision `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`:**

- **No motion input to decorations.** Only `INPUT_TYPE_BUTTON` and `INPUT_TYPE_AXIS` are delivered to `onInputOnDeco`. `INPUT_TYPE_MOTION` is declared but never sent, so hover tracking must keep a mouse-move listener.
- **What removal does.** `HyprlandAPI::removeWindowDecoration` → `CWindowPresentation::removeDecoration` → `updateDecorations()`.
  - This erases the decoration from the window's list and uncaches it from the positioner **immediately**.
  - `checkInputOnDecorations` iterates a `CDecorationSnapshot`, which holds strong references, so a decoration removed during its own `onInputOnDeco` stays alive until that call returns.
  - After removal, its positioner state (`getWindowDecorationBox`) is gone.
- **Unload removes decorations.** `PluginSystem` calls `removeWindowDecoration` for every pointer in the plugin's `m_registeredDecorations`. `removeWindowDecoration` never removes an entry from that list; see Risks.
- **Plugin dispatchers are dead.** `HyprlandAPI::addDispatcherV2` is a stub that returns `false`.
- **Lua functions work.** `HyprlandAPI::addLuaFunction(handle, "isle", "restore", fn)` registers `hl.plugin.isle.restore`, which is removed automatically on unload. The type is `PLUGIN_LUA_FN = int (*)(lua_State *)`.
- **Hyprland's Lua is `lua5_5`,** per Hyprland's `nix/default.nix`.
- **`renderText` signature:** `renderText(text, col, pt, italic, fontFamily, maxWidth, weight)`. It ellipsizes at the end only when `maxWidth > 0`.
- **hyprctl commands.** `plugin` (load/unload) and `eval` are registered hyprctl commands (`src/ipc/s1/Commands.cpp`).
- **Window tags** live in a `CTagKeeper` (`src/helpers/TagKeeper.hpp`). `getTags()` lists them, which is reached through the window's `WindowRuleApplicator`; the implementer confirms the exact access path. Tags added by the `tag` action are dynamic and are removed with `Config::Actions::tag("-<tag>", window)`.
- **`renderText` texture width** is `max(logical width, ink extent)` of the layout. With `maxWidth`, that is the width of the ellipsized text, often a few pixels under `maxWidth`. So the texture width alone cannot tell whether the title was truncated.
- **Config actions available:** `Config::Actions::moveToWorkspace(const std::string &ws, bool silent, window)`, `Config::Actions::tag(tag, window)` and `Config::Actions::focus(window)`.

## In scope

1. Islé decorations only on floating windows: added when a window becomes floating, removed when it becomes tiled.
2. Title rasterization: a title that fits is never re-rasterized on resize. A truncated title (with "…") is re-rasterized when the bar width changes.
3. Icon cache per scale.
4. On config reload, if the palette changed, invalidate the colour-dependent caches and damage every Islé bar.
5. `hl.plugin.isle.restore(address?)` as a Lua function.
6. Minimize removes leftover `isle-minimized-from:` tags before adding the new one.
7. `PLUGIN_EXIT` releases everything this spec adds: caches, minimize records and listeners.
8. Test harness: `test/hyprland.lua` gains a guarded palette block. Everything else in the nested Hyprland is driven with `hyprctl -i <instance>`.
9. `lua5_5` added to `isleBuildInputs` in `flake.nix`, with the matching `meson.build` dependency.

## Out of scope

- **New features:** double-click to maximize, middle-click close, right-click menus, config options for sizes or fonts, and drawing bars on tiled windows.
- **Decorating windows that already exist when the plugin loads at runtime.** This is expected behaviour: the plugin loads at startup. Such a window gets a bar once it becomes floating.
- **Removing decorations in `PLUGIN_EXIT`.** Hyprland already does this.
- **Removing `IsleIcon_ModeTiled`.** It is unused but kept for later.
- **Caching titles per scale.** One title state (full + truncated texture) per window is enough.
- **Drawing the "…" separately.** Pango draws it, as today.
- **Any change to `../Nixify` or to the owner's shell.**
- **The plugin-dispatcher route.** It is dead at this Hyprland revision.
- **A hyprctl command for restore.**
- **Version bumps.**
- **Fixing Hyprland's `m_registeredDecorations` stale-pointer behaviour.**
- **Window groups.** The owner does not use Hyprland's window groups or group bar. Islé's behaviour on grouped windows is not designed or tested here.

## Requirements

### R1. Decorations on floating windows only

- **Opening floating.** A window that opens floating gets exactly one Islé decoration.
- **Becoming floating.** A window that changes from tiled to floating gets exactly one Islé decoration.
  - Adding is idempotent. If several paths fire (`window.open`, then `window.floating` from Nixify's `window.open` Lua hook), the window still ends with exactly one Islé decoration.
- **Becoming tiled.** A window that changes from floating to tiled has its Islé decoration removed with `HyprlandAPI::removeWindowDecoration`. Its mouse-move and title listeners go with it.
- **Tiled windows:**
  - They own no Islé decoration and no Islé listener.
  - They never draw a bar or reserve top extents, not even for a frame.
- **Clicking Mode removes the bar.** Clicking the Mode slot of a floating window removes that window's decoration from inside its own `onInputOnDeco`. This must not crash or use freed memory.
  - The slot action stays the last thing `onInputOnDeco` does that touches Hyprland.
  - After the action runs, no call may reach the decoration's positioner or damage state (`damageEntire`, `getWindowDecorationBox`).
- **Finding Islé decorations.** Islé keeps no registry. To tell whether a window already has an Islé decoration (for the idempotent add), and to reach every Islé decoration (R4):
  - walk `Desktop::windowState()->windows()` and each window's `presentation().decorations()` at the boundary, as `HyprlandAPI::removeWindowDecoration` does;
  - recognise an Islé decoration with `dynamic_cast` to `IsleTitleBarDecoration`.
- **Maximized, fullscreen and minimized floating windows** keep their decoration. Visible behaviour is the same as today. This includes windows in `special:minimized`, which stay floating.
- **Hover:**
  - It stays driven by a mouse-move listener owned by each decoration.
  - The cost per pointer motion is one Islé callback per floating window.
  - The cheap rejection order stays: box test first, `hitTest` only when the pointer is inside the bar.
- **Removed while hovered or pressed.** A decoration removed in that state leaves no highlight state behind anywhere.

### R2. Title rasterization

`W = floor(title area width * scale) - 2`, as in v0.2. The title area is the existing `compute_isle_title_bar_title_box`: from Mode + `TITLE_PADDING` to Minimize − `TITLE_PADDING`.

Each decoration keeps:

- **The full texture.** It is `renderText(title, colour, font pixel size, false, "", maxWidth = 4096, 600)`, with 4096 in physical pixels.
  - Its width is the title's **natural width** (the layout size of the text), unless the title is longer than the cap.
  - It is rendered only when the title (`window.title` for the owning window), the font pixel size (scale) or the title colour (palette) changes.
  - Any of those changes also drops the truncated texture.
- **The truncated texture.** It exists only while the title does not fit.
  - It is `renderText(..., maxWidth = W, 600)`, and the decoration remembers the `W` it was rendered with.
  - Pango (`PANGO_ELLIPSIZE_END`, set by `renderText` when `maxWidth > 0`) chooses the cut point: it drops whole characters from the end until text + "…" fits in `W`.
  - The result is ≤ `W` wide, possibly a few pixels less because it cuts between characters. Islé never computes the cut itself.

Rules, checked on every draw:

- **The title fits** (natural width ≤ `W`): draw the full texture. No rasterization happens, however the width changes, while this holds. If a truncated texture exists, drop it.
- **The title does not fit** (natural width > `W`, or the full texture hit the 4096 cap and `W` < 4096):
  - Draw the truncated texture.
  - Rasterize it when it does not exist yet, or when `W` differs from the `W` it was rendered for.
- **Nothing to draw:** when the title area is narrower than `TITLE_MIN_WIDTH`, or the title is empty, nothing is drawn, as today.
- **Unchanged:** the look, position, vertical centring, colour and active/inactive alpha are identical to v0.2.

### R3. Icon cache per scale

- **Capacity.** Each icon (`IsleIcon_Count` of them) keeps up to 4 rasterized entries in a fixed array, keyed by pixel size.
- **Eviction.** A miss with all 4 entries full replaces the least recently used entry.
- **Colour is not a key.** On a palette change the whole cache is cleared instead (R4).
- **Steady state.** With unchanged scales and palette, drawing frames creates no textures.

### R4. Config reload

- **Compare.** On `config.reloaded`, refill the palette and compare it with the previous one.
- **If any slot changed:**
  - clear the icon cache,
  - make every title texture re-rasterize on its next draw,
  - damage every Islé decoration, so each bar shows the new colours without pointer motion or any other window change.
- **If nothing changed:** nothing is cleared or damaged.

### R5. `hl.plugin.isle.restore(address?)`

- **Registration.** Registered in `PLUGIN_INIT` with `HyprlandAPI::addLuaFunction(PHANDLE, "isle", "restore", fn)`.
  - If registration fails, show a warning notification, in the same style as the palette warning.
  - The plugin keeps working without restore.
  - It must still be callable after `hyprctl reload`. If Hyprland drops it on reload, re-register it on `config.reloaded`.
- **Argument:**
  - **A string:** a window address exactly as `hyprctl clients -j` reports it in `"address"` (`0x` followed by hex).
  - **No argument, or `nil`:** pick the last-minimized window (see below).
  - **Any other type:** return `false`.
- **The target is valid only if** it is a mapped window carrying an `isle-minimized-from:<ws>` tag. Its current workspace does not matter.
- **On a valid target:**
  1. Remove every `isle-minimized-from:` tag from it.
  2. Pick the destination:
     - If a workspace whose addressable name is `<ws>` currently exists, use it.
     - Otherwise use the focused monitor's active regular workspace. This holds even when a special workspace, including `special:minimized`, is shown over it.
  3. Move the window there non-silently, so the view switches to that workspace, and focus it.
  4. The window keeps its floating state.
  5. Return `true`.
- **Last-minimized, when no address is given:**
  - Islé records the order in which it minimizes windows.
  - Candidates are mapped windows that are on `special:minimized` and carry an `isle-minimized-from:` tag.
  - Pick the candidate Islé minimized most recently. Closed and already-restored windows are skipped.
  - Candidates with no record, for example after a plugin reload, rank oldest. Among them, the first in Hyprland's window list wins.
  - With no candidates, return `false`.
- **Record storage:**
  - No STL containers.
  - If the record is a fixed-capacity array, it holds at least 64 entries. Overflow drops the oldest record.
  - Records must never keep a closed window alive: use weak references at the Hyprland boundary.
- **Failure** (no such window, no tag, wrong argument type, or no candidate):
  - Nothing changes and the function returns `false`.
  - The reason is written to Hyprland's log.
- **Tag format.** `isle-minimized-from:<addressable name>` stays exactly as it is, because the owner's shell parses it.

### R6. Minimize tag hygiene

- **Before tagging.** When Minimize moves a window to `special:minimized`, remove any existing `isle-minimized-from:` tags first, then add the new one. The result is exactly one origin tag.
- **Record the order.** Minimize also records the window in the minimize order used by R5.
- **Unchanged:** the no-op cases stay as today. Those are: already on `special:minimized`, no workspace, and the move failed.

### R7. Unload

- **What `PLUGIN_EXIT` releases:** every listener, config value, icon cache entry, and minimize record Islé holds.
- **What Hyprland handles:** it removes the decorations and the Lua function.
- **Repeated cycles.** Load → use → unload → load again in the same Hyprland session works.

### R8. Test harness

**Palette block.** `test/hyprland.lua` keeps everything it has and gains one thing: a palette block guarded like Nixify's (`if hl.get_config("plugin.isle.base00") ~= nil then hl.config({ plugin = { isle = { ... } } }) end`). Values use Nixify's format, strings like `"0xff282828"`, and it sets at least `base01`.

**No new binds.** All test actions on the nested instance (`scripts/nested-hyprland.sh`) go through `hyprctl -i <instance>`:

| Action | Command |
|---|---|
| Load the plugin | `hyprctl -i <instance> plugin load <repo>/build/libislé.so` (absolute path) |
| Unload the plugin | `hyprctl -i <instance> plugin unload <same path>` |
| Toggle floating on the active window | `hyprctl -i <instance> eval 'hl.dispatch(hl.dsp.window.float({ action = "toggle" }))'`, the same action Nixify uses |
| Restore | `hyprctl -i <instance> eval 'hl.plugin.isle.restore()'`, or with an address |
| Inspect windows (workspace, tags, floating) | `hyprctl -i <instance> clients -j` |

## Constraints

- **AGENTS.md applies in full:**
  - no comments in code; mark outdated comments with `// TODO-UPDATE-COMMENT: <reason>` + `// ---`,
  - C-style C++,
  - no member functions beyond the `IHyprWindowDecoration` overrides the boundary requires,
  - no constructors/destructors, inheritance, virtuals, exceptions or STL containers in Islé's own code,
  - Hyprland types only at the boundary,
  - procedure names describe everything they do.
- **Lock.** `flake.lock` must not change. Never run `nix flake update`.
- **Dependencies.** The only new dependency is `lua5_5`, for headers. It is taken from the flake's `pkgs`, the same nixpkgs Hyprland is built with. No other `buildInputs` change.
- **No new config options.**
- **No visual change.** Sizes, colours, slot layout, alphas, corner rounding and Pango's "…" stay the same.
- **Interfaces that must not change:**
  - the tag format `isle-minimized-from:<ws>`,
  - the workspace name `special:minimized`,
  - the config names `plugin:isle:baseXX`.
- **Platform.** Linux only. Building and testing happen on the owner's NixOS machine, inside a running Hyprland session. This macOS checkout cannot build.
- **Build flags.** `werror=true` and `warning_level=2` stay.
- **Commits.** Never commit or push unless told to. The message format is `feat|chore|refactor|fix(islé): <message>`.

## Acceptance criteria

**Agent-runnable** (run inside `nix develop` on the NixOS machine):

1. `meson setup build --wipe && ninja -C build` exits 0. This includes no warnings, since warnings are errors.
2. `nix build .#default` exits 0, and `result/lib/libislé.so` exists.
3. `git diff --quiet flake.lock` exits 0.
4. Every comment that is new in `src/` (a `//` line in the diff whose text did not exist anywhere in v0.2's `src/`) is a `TODO-UPDATE-COMMENT` marker or its `// ---` line. Existing comments that only move are allowed.
5. Added lines under `src/` contain no `std::vector`, `std::map`, `std::unordered_map`, `std::set`, `std::list` or `std::deque`.
6. `git diff flake.nix` shows exactly one new build input, `lua5_5`, and nothing else in `isleBuildInputs`.

**Observable in the nested Hyprland:**
- Run `scripts/nested-hyprland.sh`. Find the nested instance's index with `hyprctl instances`, which lists the nested one beside the owner's session, and use it as `<instance>`.
- Load the plugin with `hyprctl -i <instance> plugin load <abs path>`.
- Talk to that instance with `hyprctl -i <instance>`.
- The owner does the pointer steps.
- Return values are not asserted; window state is, through `hyprctl -i … clients -j`.

7. **Floating only.** Use 3 tiled and 2 floating windows. Set one breakpoint on the Islé mouse-move handler and one on `InputManager.cpp:292`, the `m_events.input.mouse.move.emit` line. Over 5 seconds of pointer motion, Islé handler hits = 2 × emit hits.
8. **Toggling.** Toggle a tiled window to floating with the R8 float-toggle command: its bar appears. Toggle it back: the bar disappears, and the handler-hit ratio from AC7 drops by one.
9. **Mode click.** Click the Mode slot on a floating window. The window tiles, has no bar, and Hyprland keeps running.
10. **Hover and press.** Hovering and pressing each slot highlights exactly as in v0.2. Close is red at full alpha, the others are base05 at 0.10 / 0.18.
11. **Resize, title fits.** Set a gdb breakpoint on `Render::IHyprRenderer::renderText`. A 5-second interactive resize of a floating window whose title fits for the whole resize gives 0 hits.
12. **Title change.** A title change gives exactly 1 hit when the new title fits, and exactly 2 when it is truncated.
13. **Resize, title truncated.** Shrink the window until the title shows "…". During a resize where the title stays truncated, hits are ≤ the number of distinct title-area pixel widths, and greater than 0. Widen the window until the title fits and the "…" is gone. Widening further gives 0 more hits. The title looks as in v0.2 at every width.
14. **Steady state.** With a gdb breakpoint on `create_isle_icon_texture_from_shape`, or whatever it is renamed to, and no scale or palette change, moving the pointer and switching focus between floating windows for 10 seconds gives 0 hits.
15. **Scale cache.** With the icon-rasterization breakpoint, change the nested monitor's `scale` in `test/hyprland.lua` from 1 to 2, then back to 1.
    - The change to 2 gives exactly one hit per icon that is drawn.
    - The return to 1 gives 0 hits.
16. **Palette change.** Change `plugin:isle:base01` in `test/hyprland.lua` and save, so Hyprland auto-reloads. The active bar's background changes without any pointer motion. A reload with no palette change gives 0 hits on the icon-rasterization breakpoint.
17. **Restore, with an address.**
    - Minimize a window from workspace 2.
    - `hyprctl -i … clients -j` shows exactly one tag `isle-minimized-from:<name>`, where `<name>` is workspace 2's addressable name (expected `2`; record what is observed), and workspace `special:minimized`.
    - After `hyprctl -i … eval 'hl.plugin.isle.restore("<address>")'`, the window is on workspace 2, focused, with no `isle-minimized-from:` tag, and the view is on workspace 2.
18. **Restore, origin gone.** Minimize the only window on workspace 5, then switch to workspace 1 so workspace 5 is destroyed. `hyprctl -i … eval 'hl.plugin.isle.restore()'` restores the window to workspace 1.
19. **Restore, last minimized.** Minimize A, then B, then C. Three `hl.plugin.isle.restore()` calls restore C, B, A in that order. A fourth call changes nothing.
20. **Restore failures.** `restore("0xdeadbeef")`, `restore(42)`, and `restore` on an untagged window each change nothing.
21. **Leftover tag.** Use Hyprland's tag action through `hyprctl -i … eval` to add the tag `isle-minimized-from:9` to a window on workspace 3, then minimize it. Its tags contain exactly one origin tag: `isle-minimized-from:` followed by workspace 3's addressable name.
22. **Reload keeps restore.** After `hyprctl -i … reload`, `hl.plugin.isle.restore()` still works.
23. **Unload cycles.** `plugin unload`, `plugin load`, then `plugin unload` again, all through `hyprctl -i …`. Hyprland keeps running throughout, bars vanish on unload, and a new floating window after the second load gets a bar.

## Verification

- **There are no automated tests,** and this spec adds none. Unit tests would need a mock of Hyprland, which is out of proportion for this plugin.
- **Build and constraint checks** (AC1–6): meson/ninja, `nix build` and `git diff`/grep.
- **Behaviour checks** (AC7–23): the nested Hyprland, `$ISLE_HYPRLAND`, a debug build with debug info kept.
  - **Counts** come from gdb breakpoint hit counts (`info breakpoints`), with `commands … silent; continue; end` so the session keeps running.
    - gdb is not in the devShell. Use `nix shell nixpkgs#gdb` ad hoc; the flake stays unchanged.
    - Attach with `gdb -p <pid printed by scripts/nested-hyprland.sh>`.
  - Islé is built with meson's default `debug` buildtype, so its static functions have symbols.
  - The agent drives the nested instance itself with the R8 `hyprctl -i` commands. Steps that need real pointer motion, hover, press or interactive resize (AC7, AC9, AC10, AC11, AC13, AC14) need the owner at the pointer; the agent prepares the gdb and `hyprctl` commands for them.
- **Missing:** no automated regression for the visual output. AC10 and AC13 are judged by eye against v0.2.

## Relevant code

| File | What changes |
|---|---|
| `src/main.cpp` | Decoration lifecycle (open/floating listeners, add/remove), title re-render rule, icon cache, config-reload damage, minimize tag hygiene and record, the restore Lua function, `PLUGIN_INIT`/`PLUGIN_EXIT`. |
| `src/theme.cpp` / `src/theme.hpp` | May need a way to compare the old and new palette. Its registration logic is unchanged. |
| `src/icons.hpp` | Unchanged. `IsleIcon_ModeTiled` stays. |
| `meson.build` | Adds the Lua dependency (pkg-config name as `lua5_5` provides it). |
| `flake.nix` | Adds `pkgs.lua5_5` to `isleBuildInputs`. |
| `test/hyprland.lua` | The guarded palette block from R8. |
| `scripts/nested-hyprland.sh` | Probably unchanged. It already prints the pid used for gdb. |

## Decisions

| Decision | Reason |
|---|---|
| Per-decoration mouse-move listener, with decorations only on floating windows (Option A). | Hyprland never sends motion to decorations. The cost becomes one callback per floating window, with no registry of decorations. This was the owner's choice. |
| Remove the decoration on floating → tiled instead of keeping a zero-size one. | Tiled windows then carry nothing. This was the owner's choice. |
| Accept the `m_registeredDecorations` stale-pointer risk. | It is Hyprland behaviour the plugin cannot fix. It already applies to closed windows. It can only bite on plugin unload, which happens in testing and not in daily use, where the plugin stays loaded for the whole session. The owner does not use window groups, the one built-in removable decoration this could hit. |
| A full title texture gives the natural width. A truncated texture with Pango's "…" exists only while the title does not fit, and is re-rendered on width change. | This was the owner's design. Most titles are short and never re-rasterize on resize. Pango picks the cut point, and the look is the same as v0.2. |
| Get the natural width from the full render (capped at 4096 physical px), not from width heuristics or direct Pango calls. | `renderText` reports no "ellipsized" flag, and an ellipsized texture is narrower than `maxWidth`, so comparing widths would misread it. Calling Pango directly would add a dependency. The cost is one extra render, and only for titles that are truncated. |
| One title state per window, not per scale. | Re-rendering only happens while a window straddles monitors with different scales, which is rare. |
| Icon cache: 4 entries per icon, least recently used, cleared on a palette change. | It covers every realistic monitor-scale mix with fixed memory and no STL. |
| Damage only when the palette actually changed. | This was the owner's choice. It avoids needless repaints on unrelated reloads. |
| Restore is a Lua function, `hl.plugin.isle.restore`, not a dispatcher. | `addDispatcherV2` is a stub at this revision. Lua fits the Lua config and the shell's existing `hyprctl eval` use. |
| Add `lua5_5` as a dependency. | This was approved by the owner. It is needed for the Lua C API headers. Hyprland already links it. It is the only exception to "no new buildInputs". |
| If the origin workspace is gone, restore to the focused monitor's active regular workspace. | This was the owner's choice. The user sees the window where they are. |
| Restore switches the view to the window's workspace and focuses the window (non-silent move). | This was the owner's choice. A restore is a request to see the window, even when the shell is the caller. |
| Minimize removes leftover origin tags first. | This guarantees exactly one tag for the shell to parse. |
| No decorations for windows that exist when the plugin loads. | The plugin loads at startup. Testing uses load, then spawn or toggle. This was the owner's choice. |
| Keep `IsleIcon_ModeTiled`. | It is planned for later use. This was the owner's choice. |
| Drive the nested Hyprland with `hyprctl -i <instance>` (load/unload, float toggle, restore, inspection), with no test binds. | This was the owner's choice. It is how the owner already tests. |
| Use gdb via `nix shell nixpkgs#gdb`, not via the flake. | It keeps the flake's devShell unchanged for a tool used only in verification. |

## Open questions

None.

## Risks

- **Stale decoration pointers on unload.** Every float toggle adds a pointer to Hyprland's `m_registeredDecorations`, which is never pruned. On unload, Hyprland removes decorations by address match. If the memory of a freed Islé decoration was reused by another removable decoration (another plugin's, or a group bar), unload could remove that one. Borders, shadows and glows are protected. Unload also gets slower with every toggle in the session.
  - It only happens on unload. In daily use the plugin is loaded at startup and never unloaded.
  - The owner does not use window groups, so no group bar is at stake.
- **Lua function across reloads.** Whether `addLuaFunction` survives `hyprctl reload` is not verified. R5 requires re-registering if it does not, and AC22 checks it.
- **Event order on window open.** The order of Islé's `window.open`, Nixify's Lua `window.open` hook and `window.floating` is not guaranteed. R1's idempotent add covers this, but it must be checked with Nixify's actual floating-workspace flow.
- **Natural width includes ink overhang.** The full texture's width is `max(logical, ink)`. A glyph that overhangs (an italic-like final letter) can make a title that just fits count as not fitting, so it shows "…" a pixel or two earlier than v0.2 would. This is visually negligible.
- **Very long titles.** A title over 4096 physical px is cut by Pango in the full texture. It only matters for bars wider than 4096 px, where it then shows "…" at 4096.
- **Resizing a truncated title still costs Pango work.** It is one render per distinct width, as today. Accepted by the owner.
- **Workspace lookup by addressable name.** No Hyprland API was identified for "does a workspace with this addressable name exist". The implementer finds one, or walks the workspace list at the boundary. What `addressableName()` returns for a numbered workspace is also not verified; AC17 records it.
- **Lua pkg-config name.** `meson.build` must use whatever name `pkgs.lua5_5` ships (e.g. `lua5.5` or `lua`). The wrong name fails the build loudly, so the risk is low.
- **Owner time.** Pointer-driven acceptance needs the owner, so verification cannot be fully automated.
