# PLAN: Islé performance and behaviour pass

Source of truth: `SPEC.md`. Baseline (v0.2): commit `a013ddb`. Hyprland revision: `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`.

## Overview

Seven tasks on three stacked branches, in this order (T2 and T3 were dropped, see "Decisions after planning"):

| Branch | Tasks | Covers |
|---|---|---|
| `chore/test-harness` | T1 | R8 |
| ~~`feat/floating-only-decorations`~~ | ~~T2, T3~~ | dropped: R1 is not implemented |
| `feat/raster-caches` | T4, T5, T6 | R3, R2, R4 |
| `feat/minimize-restore` | T7, ~~T8, T9~~ | R6 (tag hygiene only); T8 and T9 dropped: R5 and scope item 9 are not implemented |

- Almost every task edits `src/main.cpp`, so the tasks run one after another and each branch starts from the tip of the previous one.
- R7 (unload) is not a task of its own. Each task releases what it adds in `PLUGIN_EXIT`.
- A final acceptance pass (AC1–23, with the owner at the pointer) follows T9. It produces no commit.
- Nothing in this plan was built or run. This checkout is on macOS, which has no `hyprctl` and cannot build the plugin.

## Decisions after planning

- **Decorations stay on every window (owner, after T2's review).** A tiled window keeps a zero-height decoration, as in v0.2. T2 and T3 are dropped and SPEC R1 is not implemented.
  - **Why:** Hyprland changes floating state without emitting `window.floating` in four cases: a swap of a tiled and a floating window, a group toggle (only the active member is reported), a window joining a group, and the Dwindle and Master layouts forcing a too-big window to float. A floating-only decoration would miss each of them. A decoration on every window asks `isFloating()` each time it is positioned or drawn, so it needs no event.
  - **Cost kept:** each window's mouse-move listener still runs on every pointer motion, tiled windows included, with an early exit for tiled ones.
  - **Spec parts this supersedes:** R1, the "Mode click removes the bar" rules, AC7, AC8 and the "no bar" part of AC9, and scope item 1. Open question 6 no longer applies: the tiled guards stay.
  - **T4 and T6:** "every Islé decoration" now includes the zero-height ones on tiled windows. Damaging them is harmless.
  - `feat/raster-caches` now starts from `chore/test-harness`.
- **One title texture, not two (owner, during T5).** Each decoration keeps a single title texture that is either the full title or the title cut at `W`, plus the full title's width and the `W` it was cut for (0 when full).
  - **Why:** only the full title's width is needed while the title is truncated, not the full texture itself. There is less state to keep in sync and nothing is held that is not drawn.
  - **Cost:** one extra render when a title goes from truncated back to fitting.
  - **Spec parts this supersedes:** R2's "each decoration keeps the full texture and the truncated texture". AC11, AC12 and AC13 hold as written.
  - **T6:** there is one title texture per decoration to drop. The colour is still part of its key, so after a palette change the next draw re-renders it without being told.
- **Restore stays in the owner's shell (owner, after T7).** T8 and T9 are dropped: Islé gets no `hl.plugin.isle.restore` function and no minimize record.
  - **Why:** the shell already lists the windows on `special:minimized` and restores them from the `isle-minimized-from:<name>` tag, which T7 now keeps to exactly one. When the origin workspace no longer exists, the shell can see that at restore time and use the current workspace instead.
  - **Left to the shell:** the fallback for a missing origin workspace, removing the origin tag after a restore (otherwise T7 removes it at the next minimize), and any "last minimized" order.
  - **Spec parts this supersedes:** R5, the "record the order" part of R6, scope items 5 and 9, and AC17, AC18, AC19, AC20 and AC22. `lua5_5` is not added, so `flake.nix` and `meson.build` stay unchanged and AC6 now expects no new build input. Open question 7 no longer applies.

## Open questions

Decide these before work starts.

1. **Where do the task agents run?** Every Verify command needs the NixOS machine, inside a running Hyprland session. This macOS checkout can only edit files. Confirm that the tasks will be run there.
2. **Do the task commits count as "explicitly told"?** Your rules make each task one commit; AGENTS.md says never commit unless told. I assume that starting a task authorises its one commit, with no push. Confirm, and confirm the branch names above.
3. **Minimize needs a real click.** Islé's minimize has no trigger other than a click on the Minimize slot, so an agent cannot run AC17, AC19 or AC21 alone. The spec's list of owner-at-pointer steps omits them. Options:
   - **(a, recommended)** The agent verifies T7 and T9 with a stand-in for minimize (a silent move to `special:minimized` plus the tag, over `hyprctl eval`), and you do the real clicks in the final acceptance pass. The stand-in cannot test the minimize order (AC19) or the leftover-tag cleanup (AC21), so T7 and the no-argument path of T9 are "read fully".
   - (b) Allow a pointer-injection tool, run ad hoc with `nix shell` (for example `wlrctl` or `ydotool`). This is a new verification-only dependency, and I have not checked that it works on the nested instance.
   - Hyprland has a cursor-move action, `hl.dsp.cursor.move({ x, y })`. It may be enough to drive hover (AC7, AC10, AC14) without you, but I did not check that it emits the mouse-move event, and it cannot click.
4. **Where do the verify recipes live?** The gdb hit-count recipe and the static checks are written inline in this file (see "Verify recipes"). The spec adds no test files, so I recommend keeping them inline. The alternative is a new `scripts/` file, which the spec does not list.
5. **How is the 4096 cap detected (R2)?** R2 says the title "does not fit" when the full texture "hit the 4096 cap". A capped texture is a few pixels under 4096, so its width cannot show that it was capped. I recommend one rule: the title does not fit when the full texture is wider than `W`. The only difference from R2 is for bars between about 4090 and 4096 px wide, which show the title already cut at 4096 instead of re-cutting at `W`.
6. **Keep the tiled guards?** After T3 a tiled window has no decoration, so the `isFloating()` checks in `getPositioningInfo`, `draw` and the hover handler are no longer reached in normal use. I recommend keeping them: they cost nothing and cover the moment between the float toggle and the removal. Removing them would also remove `IsleWindowFlag_Floating`.
7. **How does the plugin link Lua (T8)?** If `meson.build` takes the full `lua5_5` dependency, the plugin links its own `liblua`. If that library is static, the plugin would carry a second copy of Lua and run it on Hyprland's `lua_State`. I recommend taking only the headers (meson `partial_dependency(compile_args: true, includes: true)`) and letting Hyprland provide the symbols at load. This is still exactly one new build input.
8. **Dependencies, for the record.** `lua5_5` is the only new build input (approved in the spec). `gdb` is used ad hoc through `nix shell nixpkgs#gdb` (approved in the spec). Nothing else is added unless you choose 3(b).

## Spec claims checked against Hyprland's source

- **The Lua function survives reload.** `reregisterLuaPluginFns()` runs on every reload (`src/config/lua/ConfigManager.cpp:704`), and registering the same name twice is an error (`:1270`). So T8 adds no re-register on `config.reloaded`; doing so would fail and show the R5 warning on every reload. AC22 still checks it.
- **Tags are not dynamic.** The spec says tags added by the `tag` action are dynamic. `Config::Actions::tag` calls `applyTag(tag)` with `dynamic = false`, so the tag is stored without a trailing `*`. Removal with `-<stored tag>` works either way. T7 and T8 match by prefix and remove the exact stored string.
- **Tag access path:** `w->m_ruleApplicator->m_tagKeeper.getTags()`, a `std::set<std::string>`.
- **Floating at open.** A window floated by a rule already reports `isFloating()` when `window.open` fires (`Window.cpp:1233`, `:1301`, emit at `:1508`). `window.floating` is emitted only from `CLayoutManager::changeFloatingMode`, after the state has changed, so it does not fire for such a window.
- **Unload order.** `PLUGIN_EXIT` runs first; Hyprland then removes the decorations, and unloads the library after that. A decoration's own textures and listeners are freed in that second step.
- **`hyprctl decorations <window selector>` exists** (`src/ipc/s1/Commands.cpp`, `decorationRequest`) and prints each decoration's display name. It gives a pointer-free check for R1: "Islé" appears exactly once on a floating window and never on a tiled one.
- **Workspace lookup by addressable name.** `State::workspaceState()` returns a `State::Workspace::CState`, which has `workspaces()` (the live list) and `find(const STarget &)`. T8 walks `workspaces()` and compares `addressableName()`, which needs no further API.

## Risks

- **Unverified plan.** No command here has been run. The first task on the NixOS machine may show that a recipe needs adjusting; fix the recipe in this file before going on.
- **The bar must vanish on removal.** `removeDecoration` recalculates the window, but I did not confirm that it damages the old bar area. T3 checks that no stale bar is left on screen (owner's eye in AC8 and AC9).
- **Restore under a shown special workspace.** Whether a non-silent move hides `special:minimized` when it is shown was not checked. AC18 covers it.
- **Stacked branches.** A change requested in review of an early branch means rebasing the later ones.
- The spec's own Risks section applies unchanged.

## Verify recipes

All commands run on the NixOS machine from the repo root.

**BUILD** (every task):

```sh
nix develop -c sh -c 'meson setup build --wipe && ninja -C build'
```

**STATIC** (every task that touches `src/`, `flake.nix` or `flake.lock`):

```sh
git diff --quiet a013ddb -- flake.lock
! git diff a013ddb -- src | grep -E '^\+' | grep -E 'std::(vector|map|unordered_map|set|list|deque)'
git diff a013ddb -- src | grep -E '^\+[^+]' | grep '//'
```

The last command must print only `TODO-UPDATE-COMMENT` markers, their `// ---` lines, or comments that already exist in `a013ddb`'s `src/`.

**NESTED** (start a nested instance and load the plugin):

```sh
nix develop -c scripts/nested-hyprland.sh        # prints "pid: <pid>"
hyprctl instances                                # find the nested <instance>
hyprctl -i <instance> plugin load "$PWD/build/libislé.so"
hyprctl -i <instance> eval 'hl.exec_cmd("ghostty --gtk-single-instance=false")'
hyprctl -i <instance> clients -j
hyprctl -i <instance> decorations address:<address>     # prints "none" for an unknown window
```

**ACTIONS** (window actions over `hyprctl -i <instance> eval '<lua>'`; `W` is `window = "address:<address>"`). The names come from Hyprland's `LuaBindingsDispatchers.cpp`; the first agent to use one confirms the argument form.

| Action | Lua |
|---|---|
| Toggle floating | `hl.dispatch(hl.dsp.window.float({ action = "toggle", W }))` |
| Resize by a step | `hl.dispatch(hl.dsp.window.resize({ x = -40, y = 0, relative = true, W }))` |
| Add or remove a tag | `hl.dispatch(hl.dsp.window.tag({ tag = "+isle-minimized-from:2", W }))` (`-` removes) |
| Move silently to a workspace | `hl.dispatch(hl.dsp.window.move({ workspace = "special:minimized", follow = false, W }))` |
| Switch workspace | `hl.dispatch(hl.dsp.focus({ workspace = "2" }))` |
| Spawn a terminal | `hl.exec_cmd("ghostty --gtk-single-instance=false")` |

**STAND-IN** for a Minimize click: the silent move to `special:minimized`, then the `+isle-minimized-from:<ws>` tag. It writes no minimize record.

**COUNT** (breakpoint hits over a period, without stopping Hyprland and without a person at gdb):

```sh
nix shell nixpkgs#gdb -c gdb -p <pid> -batch \
  -ex 'handle SIGUSR1 stop nopass' \
  -ex 'break <location 1>' -ex 'ignore 1 100000000' \
  -ex 'break <location 2>' -ex 'ignore 2 100000000' \
  -ex 'continue' -ex 'info breakpoints' -ex 'detach' > count.txt &
# do the actions, then:
kill -USR1 <pid>; wait; grep 'already hit' count.txt
```

- Each breakpoint gets its own `ignore`, so none of them stops the process while gdb still counts the hits. `SIGUSR1` sent to Hyprland ends the `continue`; `nopass` keeps the signal from reaching Hyprland.
- This differs from the spec's `commands … silent; continue; end`, which gives the same counts but needs a person to interrupt gdb.
- A breakpoint with no "already hit" line had 0 hits.
- `count.txt` goes in a temporary directory, not the repo.
- The first agent to use the recipe confirms it on the nested instance.
- **Confirmed variant (T4).** `ptrace_scope` is 1 on the NixOS machine, so `gdb -p` fails. Start the nested Hyprland under gdb instead, with pending breakpoints, one phase per `SIGUSR1` (counts are cumulative; subtract the previous phase):
  ```sh
  nix develop -c sh -c 'setsid nix shell nixpkgs#gdb -c gdb -batch \
    -ex "set breakpoint pending on" -ex "handle all nostop noprint pass" -ex "handle SIGUSR1 stop print nopass" \
    -ex "break <location 1>" -ex "ignore 1 100000000" \
    -ex run -ex "info breakpoints" -ex continue -ex "info breakpoints" -ex continue -ex kill \
    --args "$ISLE_HYPRLAND" -c "$PWD/test/hyprland.lua" < /dev/null > <tmp>/count.txt 2>&1 &'
  hyprctl instances                      # the nested pid is the one to signal
  # phase actions, then: kill -USR1 <pid>; grep 'already hit' <tmp>/count.txt | tail
  ```
  Add one `-ex "info breakpoints" -ex continue` pair per phase.

## Tasks

### Branch `chore/test-harness`

#### T1. Add the guarded palette block to the test config

- **Branch:** `chore/test-harness`
- **What and why:** `test/hyprland.lua` gains the R8 palette block: `if hl.get_config("plugin.isle.base00") ~= nil then hl.config({ plugin = { isle = { ... } } }) end`, with values like `"0xff282828"` and at least `base01` set. Later tasks change this value to test a palette change (AC16). Nothing else in the file changes, and no binds are added.
- **Files:** `test/hyprland.lua`
- **Verify:** NESTED, then `hyprctl -i <instance> configerrors` reports no errors, and `hyprctl -i <instance> getoption plugin:isle:base01` shows the value set in the file. Run `configerrors` once before `plugin load` too: no errors there proves the guard.
- **Review:** spot-check
- **Depends on:** none
- **Parallel:** yes
- **Status:** done (commit `d27200c`, merged into `main`)
- **Summary:** `test/hyprland.lua` gains the R8 palette block, guarded by `hl.get_config("plugin.isle.base00") ~= nil`, setting `base01 = "0xff3c3836"` and `base05 = "0xffd5c4a1"`.
  Nothing else in the file changed; no binds were added.
- **Verify (result):** not run: the work was done on macOS, with no `hyprctl`, no nested Hyprland and no Lua interpreter. On the NixOS machine, from the repo root:
  ```sh
  nix develop -c sh -c 'meson setup build --wipe && ninja -C build'
  nix develop -c scripts/nested-hyprland.sh
  hyprctl instances
  hyprctl -i <instance> configerrors                    # expect no errors (guard skips the block)
  hyprctl -i <instance> plugin load "$PWD/build/libislé.so"
  hyprctl -i <instance> configerrors                    # expect no errors
  hyprctl -i <instance> getoption plugin:isle:base01    # expect "int: 4282136630" (0xff3c3836) and "set: true"
  ```
- **Notes:**
  - Both values differ from the plugin defaults (`0xFF282828`, `0xFFD8D8D8`), so `getoption` showing them proves the block ran.
  - `base05` is set as well because T4 and T6 edit `base05` in this file; AC16 edits `base01`.
  - Nixify's real palette block is guarded by `pcall(require, "colorscheme")`, not by `hl.get_config`. This follows the guard R8 writes out.
  - `getoption` prints a colour as a decimal integer, not as the hex string in the file.
- **Review findings:** the adversarial review found no defects. Reading Hyprland's source, it confirmed that the dotted key matches the registered name, that the guard raises no config error before the plugin is loaded, and that `plugin load` and `plugin unload` each queue a config reload, so the block applies without a manual reload.
- **Harness:** nothing.

### Branch `feat/floating-only-decorations`

#### T2. Add the decoration only when a window is floating

- **Branch:** `feat/floating-only-decorations`
- **What and why:**
  - On `window.open`, add a decoration only if the window is floating.
  - On `window.floating`, add one if the window is now floating.
  - The add is idempotent: before adding, walk the window's `presentation().decorations()` and `dynamic_cast` each to `IsleTitleBarDecoration`; if one is found, do nothing. No registry is kept.
  - A window that goes from floating to tiled keeps its zero-size decoration in this task, as in v0.2. T3 removes it.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED, then:
  - a window opened tiled: `decorations address:<address>` shows no "Islé";
  - toggle it floating (ACTIONS): "Islé" appears exactly once;
  - toggle tiled and floating again twice: still exactly once;
  - a window that opens floating (add a float window rule over `eval`, then spawn a terminal): "Islé" appears exactly once.
- **Review:** read fully
- **Depends on:** T1
- **Parallel:** no
- **Status:** dropped (owner decision). Only the rename of the floating-change listener was kept: `recalculate_isle_window_decoration_positioning_on_window_floating_change` is now `update_isle_window_decoration_on_window_floating_change`, with the old name in a comment above it. Commit `6a7254e`, merged into `main`. The STATIC comment check prints that one owner-requested comment line; that is expected.

#### T3. Remove the decoration when a window becomes tiled

- **Branch:** `feat/floating-only-decorations`
- **What and why:**
  - On `window.floating`, if the window is now tiled, find its Islé decoration and call `HyprlandAPI::removeWindowDecoration`. Its listeners go with it.
  - A Mode click now removes the decoration from inside its own `onInputOnDeco`. Audit that path: the slot action stays the last call that touches Hyprland, and nothing after it calls `damageEntire`, `getWindowDecorationBox` or reads a member.
  - The floating-change handler no longer needs the forced positioner recalculation if removal already does it; keep it only if the bar otherwise stays on screen.
  - Apply the answer to open question 6.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED, then:
  - toggle a floating window to tiled: `decorations` shows no "Islé", and `clients -j` shows `"floating": false`;
  - toggle floating/tiled 20 times in a loop: the instance still answers `hyprctl -i <instance> version`;
  - COUNT on `update_isle_title_bar_hovered_slot_and_disarm_pressed_slot_from_cursor` with 3 tiled and 2 floating windows, if pointer motion is available (owner, AC7).
  - Owner check in the final pass: AC8, AC9, AC10.
- **Review:** read fully
- **Depends on:** T2
- **Parallel:** no
- **Status:** dropped (owner decision; never started)

### Branch `feat/raster-caches`

#### T4. Cache icons per pixel size, four entries per icon

- **Branch:** `feat/raster-caches`
- **What and why:** `isle_icon_textures` becomes a fixed array of 4 entries per icon, keyed by pixel size, with least-recently-used replacement on a full miss (R3). Colour stops being a key, so this task also adds the palette comparison from R4: on `config.reloaded`, fill a new palette, compare the 16 values with the current one, and clear the icon cache only if one changed (`theme.cpp` gains a compare procedure only if that reads better). Without the comparison, the reload caused by editing `scale` would clear the cache and break AC15. `PLUGIN_EXIT` clears the cache as today.
- **Files:** `src/main.cpp`, possibly `src/theme.cpp`, `src/theme.hpp`
- **Verify:** BUILD, STATIC, NESTED with two floating windows, then COUNT on `create_isle_icon_texture_from_shape`:
  - change the monitor `scale` in `test/hyprland.lua` from 1 to 2: one hit per icon drawn;
  - change it back to 1: 0 hits (AC15);
  - `hyprctl -i <instance> reload` with no change: 0 hits;
  - change `base05` in `test/hyprland.lua` and save: one hit per icon drawn.
- **Review:** read fully
- **Depends on:** T1
- **Parallel:** no
- **Status:** done (on `feat/raster-caches`)
- **Summary:** `isle_icon_textures` is now `[IsleIcon_Count][4]` entries keyed by pixel size, with a use counter for least-recently-used replacement; colour is no longer a key.
  `config.reloaded` fills a new palette, `memcmp`s it with the current one, and only on a change stores it and clears the icon cache. `theme.cpp` is unchanged.
- **Verify (result):** BUILD passes. STATIC: `flake.lock` unchanged, no STL containers added, and the only `//` line is the owner's earlier rename comment from T2. NESTED with two floating decorated windows, under the gdb counting recipe below (breakpoints on `create_isle_icon_texture_from_shape` and, to prove the bars redrew, on the cache lookup):
  - first draw after load: 4 creates (one per icon drawn: Mode, Minimize, Maximize, Close);
  - `scale` 1 → 2 in `test/hyprland.lua`: 4 creates, 152 lookups;
  - `scale` 2 → 1: 0 creates, 152 lookups (AC15);
  - `hyprctl -i <instance> reload` with no change: 0 creates, 96 lookups;
  - `base05` changed: 4 creates, 144 lookups. The reload already redraws the bars, so no other action was needed.
  `test/hyprland.lua` was restored afterwards.
- **Notes:**
  - The COUNT recipe as written fails here: `kernel.yama.ptrace_scope` is 1, so `gdb -p` gets "ptrace: Operation not permitted". Starting the nested Hyprland as gdb's child works; the recipe now has that variant.
  - `nested-hyprland.sh` leaves a second `Hyprland` process per instance (a child that outlives the main one and ignores SIGTERM); it needed `kill -9` after the instance exited.
  - Windows open before `plugin load` get no decoration (v0.2 behaviour), so the terminal started by the config has no bar; open new ones after loading.
  - Hyprland reuses a closed window's address for the next one, so an address in notes may point at a different window later.
  - The title texture is still keyed by colour; T5 replaces it.
- **Harness:** AGENTS.md could say that `ptrace_scope` is 1 on this machine, so gdb must start Hyprland rather than attach to it.
- **Review findings:** the adversarial review found the cache, the scale 1 → 2 → 1 path, the no-change reload and `PLUGIN_EXIT` correct. Left as they are (owner decision):
  - the lookup keeps its short name, `get_or_create_isle_icon_texture`, with the long name in the owner's comment above it;
  - a failed rasterization is stored as the newest entry, so repeated failures at one size push out good entries; it needs `create_isle_icon_texture_from_shape` to fail;
  - `argb` is still a parameter of the lookup but not a key; the only caller always passes `base05`.

#### T5. Keep a full and a truncated title texture

- **Branch:** `feat/raster-caches`
- **What and why:** Replace `IsleTitleTexture` with the R2 state: a full texture (`maxWidth = 4096`) keyed by title, font pixel size and colour, and a truncated texture with the `W` it was rendered for. On each draw: full texture if it fits, otherwise the truncated one, rasterized only when missing or when `W` changed. A title, size or colour change drops both. Apply the answer to open question 5. Position, centring, colour and alpha stay as in v0.2.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED with one floating window, then COUNT on `Render::IHyprRenderer::renderText`:
  - resize the window in steps (ACTIONS) while the title fits: 0 hits (AC11);
  - set a short title (`printf '\033]2;short\007'` in the terminal): exactly 1 hit; set a title longer than the bar: exactly 2 hits (AC12);
  - resize while truncated: hits > 0 and ≤ the number of distinct widths; widen until it fits, then further: 0 more hits (AC13).
  - Owner check in the final pass: the look against v0.2 (AC13).
- **Review:** read fully
- **Depends on:** T4
- **Parallel:** no
- **Status:** done (committed on `main`, with the one-texture design from "Decisions after planning")
- **Summary:** `IsleTitleTexture` drops `max_pixel_width` and gains `full_title_width` and `truncated_title_width` (0 when the texture is the full title). `get_or_render_isle_title_texture` renders the full title at `TITLE_FULL_TEXTURE_MAX_PIXEL_WIDTH` (4096) to measure it, then re-renders only when the wanted form, full or cut at `W`, differs from the one held.
  `draw` calls that procedure and no longer compares widths itself.
- **Verify (result):** BUILD passes. The COUNT checks (AC11, AC12, AC13) were not run for this version; the counts measured earlier were for a discarded two-texture version. Expected: 0 while the title fits, 1 or 2 on a title change, 1 per new `W` while truncated, 1 at the crossing from truncated to fitting.
- **Review findings:** the adversarial review read the code without running it and found the title change, AC11, AC12 and AC13 paths correct. Left as they are (owner decision):
  - a truncated title on a window drawn on two monitors with different scales renders twice per monitor per frame, where v0.2 rendered once;
  - `misc:font_family` is not part of the key, so after a font change a fitting title keeps the old font, and `full_title_width` stays measured in the old font, until the title, scale or colour changes. T6 could cover this by dropping the title textures on every reload;
  - if the truncated render returned null, each later draw would render twice; no such path was found in `renderText`;
  - a title whose ink overhang alone exceeds `W` is re-rendered per width with the same result.

#### T6. Repaint every bar when the palette changes on reload

- **Branch:** `feat/raster-caches`
- **What and why:** T4 already compares the palettes and clears the icon cache. This task adds the rest of R4 to the "changed" branch: drop every decoration's title textures and call `damageEntire` on every Islé decoration, found by walking the windows as in T2. If nothing changed, nothing is dropped or damaged.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED with one floating window that nothing else redraws, then COUNT on `create_isle_icon_texture_from_shape` and `Render::IHyprRenderer::renderText`:
  - `hyprctl -i <instance> reload` with no change: 0 hits on both;
  - change `base05` in `test/hyprland.lua` and save, with no pointer motion or other action: icon hits = icons drawn, and at least 1 `renderText` hit. The hits prove the bar was redrawn, which only the damage can cause.
  - Owner check in the final pass: the bar colour changes on its own (AC16).
- **Review:** read fully
- **Depends on:** T5
- **Parallel:** no
- **Status:** done (no code change; accepted by the owner without an adversarial review, since there is no source diff)
- **Summary:** nothing to add. Hyprland's own reload already damages every visible Islé decoration, and T4 and T5 already handle the icon cache and the title texture.
  A version that walked the windows and called `damageEntire` on each Islé decoration was written, built and STATIC-checked, then removed because it repeated what Hyprland already does.
- **Verify (result):** BUILD and STATIC pass on the unchanged tree (`flake.lock` unchanged, no STL containers, only the existing comment lines). Three nested runs, each with gdb starting Hyprland (T4's variant), on the unchanged HEAD build:
  - run 1, one floating window, breakpoints on `create_isle_icon_texture_from_shape`, `Render::IHyprRenderer::renderText` and `IsleTitleBarDecoration::draw`:
    - idle, about 6 s: 0 creates, 0 `renderText`, 65 draws;
    - `reload` with no change: 0 creates, 0 `renderText`;
    - `base05` changed in `test/hyprland.lua` and saved: 4 creates, 1 `renderText`;
  - run 2, two floating windows, breakpoints on creates, `renderText`, `IsleTitleBarDecoration::updateWindow` and `IsleTitleBarDecoration::damageEntire`:
    - `reload` with no change: 0 creates, 0 `renderText`, 12 `updateWindow` → `damageEntire`;
    - `base05` changed: 4 creates, 2 `renderText` (one title per window), 12 `updateWindow` → `damageEntire`;
  - run 3, one floating window, a backtrace on every `damageEntire` across a `reload`: 6 calls, all of them `updateWindow` ← `CWindowPresentation::updateDecorations` ← `CPropRefresher::refreshProp`. The six calls come from `updateAllRules`, `CHLWorkspace::updateWindows`, `updateWindowDecos` and `updateAllWindowsDecorations`. No other caller appeared.
  - `test/hyprland.lua` was restored. All three instances were shut down, and the leftover child `Hyprland` was `kill -9`ed each time.
  - Not run: the owner's look at the bar recolouring on its own (AC16, final pass).
- **Notes:**
  - `CConfigManager::postConfigReload` calls `refresher()->scheduleRefresh(REFRESH_ALL)` (`ConfigManager.cpp:822`). Its `REFRESH_WINDOW_STATES` branch calls `updateDecorations()` for every mapped, non-hidden window, which calls Islé's `updateWindow` (that is, `damageEntire`). It also calls `damageMonitor` on every monitor. So R4's "damage every Islé decoration" holds on every reload, whether or not the palette changed.
  - Hidden windows (other workspaces) are skipped by `updateDecorations`. They are drawn again anyway when they are shown, and their title and icon keys then pick up the new colour.
  - The title texture needs no drop: its key includes `argb` (T5), so the first draw after a palette change re-renders it.
  - The Verify premise "one floating window that nothing else redraws" does not hold in the nested instance: decorations are drawn about 10 times a second while idle, so a `renderText` hit alone cannot prove what caused the redraw. The backtrace in run 3 is what shows where the damage comes from.
  - `renderText` has two overloads. A breakpoint on the name covers both, and one Islé title render counted as one hit.
  - T5's review finding (a `misc:font_family` change is not seen) is not covered. Dropping the title textures on every reload would fix it, but R4 does not ask for that.
  - If a later Hyprland stops refreshing window states on reload, the walk described in SPEC R1 ("Finding Islé decorations") is the fix. The removed version was the 4-line loop in the "changed" branch of `fill_isle_theme_palette_and_release_icon_textures_if_changed_on_config_reload`.
- **Harness:** the T4 gdb recipe needs one `-ex continue` for each `SIGUSR1` after the first, plus one more to reach `kill`. I miscounted once, and Hyprland stayed alive until one more signal was sent. To get backtraces without a person at gdb, use a `-x` command file that does `disable`, `run`, `enable`, then `commands N / silent / bt 6 / continue / end`. AGENTS.md could note that `pkg-config` gives no Hyprland include dir in `nix develop`; `build/compile_commands.json` has the `/nix/store/...-hyprland-...-dev/include` path, and `builtins.getFlake` gives the source path through `inputs.hyprland.outPath`.

### Branch `feat/minimize-restore`

#### T7. Leave exactly one origin tag when minimizing

- **Branch:** `feat/minimize-restore`
- **What and why:** Before adding the new tag, Minimize removes every tag starting with `isle-minimized-from:` (R6). Removing a tag changes the set being walked, and copying it into an STL container breaks AC5, so the removal loops: find the first matching tag, remove that exact string with `Config::Actions::tag("-" + tag, w)`, repeat until none match. The no-op cases stay as they are. The removal is written as its own procedure because T8 uses it too. Take `getTags()` with `auto`: writing `std::set` in an added line fails the STATIC check.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC. The behaviour (AC21) needs a Minimize click; see open question 3. T8 gives the removal procedure its first agent-run check (the two-tag case).
- **Review:** read fully
- **Depends on:** T6
- **Parallel:** no
- **Status:** done (on `feat/minimize-restore`)
- **Summary:** a new procedure, `remove_every_isle_minimized_origin_tag_from_window`, loops until no tag matches, at most `MINIMIZED_ORIGIN_TAG_REMOVAL_LIMIT` (8) times: it finds the first tag starting with `isle-minimized-from:`, copies it into a `std::string` and removes it with `Config::Actions::tag("-" + tag, w)`.
  Minimize calls it after the move to `special:minimized` succeeds and before it adds the new tag, so the three no-op cases are unchanged.
- **Verify (result):**
  - BUILD: `meson setup build --wipe && ninja -C build` inside `nix develop` passes (werror), with the procedure called from Minimize.
  - STATIC: `flake.lock` is unchanged from `a013ddb`, and no added line has an STL container. The comment check prints only lines from T4, T5 and T10, which were already on the branch; `git diff HEAD -- src` adds no comment.
  - Not run: AC21. Only a pointer click on Minimize reaches the procedure, so it is "read fully" (open question 3, option a). Its first run by an agent is T8's two-tag STAND-IN case.
  - AC21 steps for the owner: run NESTED with one floating window on workspace 2. Add `+isle-minimized-from:9` with the tag ACTION, then click Minimize. `hyprctl -i <instance> clients -j` should show the window on `special:minimized` with a single origin tag, `isle-minimized-from:2`.
- **Notes:**
  - `CTagKeeper::applyTag("-<tag>")` erases the exact stored string when it is present (`TagKeeper.cpp:22-38`), and that string was taken from the set itself.
  - The loop is bounded (owner decision, after the review). A window rule that matches on a tag and adds an `isle-minimized-from:` tag puts the tag back inside `Config::Actions::tag`, so an unbounded loop would never end and would freeze Hyprland. With the bound, such a window keeps the rule's tag, and after 8 removals any further leftover tags stay.
  - The tag is copied before `Config::Actions::tag` runs, because the removal invalidates the iterator of the set being walked.
  - Each removal and the final add call `propertiesChanged(RULE_PROP_TAG)`, which ends by emitting `window.updateRules` (`WindowRuleApplicator.cpp:646`). A window with N old tags therefore gets N+1 rule passes on minimize, and T10's listener runs once for each. This is harmless.
- **Harness:** nothing went wrong. The worktree had no `build/` yet, so the Hyprland include path used to read headers came from the main checkout's `build/compile_commands.json`.
- **Review findings:** the adversarial review read the code against Hyprland's source without running it. It found the unbounded loop above, now fixed with the bound, and the N+1 rule passes already in Notes, left as they are. Exact-string removal, iterator safety, the three no-op cases, the tag format and AC5 were found correct.

#### T8. Add `hl.plugin.isle.restore(address)`

- **Branch:** `feat/minimize-restore`
- **What and why:**
  - `flake.nix` adds `pkgs.lua5_5` to `isleBuildInputs`; `meson.build` adds the Lua dependency under the pkg-config name that package ships, linked as decided in open question 7.
  - `PLUGIN_INIT` registers `restore` with `HyprlandAPI::addLuaFunction(PHANDLE, "isle", "restore", fn)` and shows a warning notification if that fails. No re-register on reload (see the checked claims).
  - With a string address: find the mapped window, require an `isle-minimized-from:<ws>` tag, remove the origin tags (T7's procedure), pick the workspace named `<ws>` or else the focused monitor's active regular workspace, move there non-silently, focus the window, return `true`.
  - With no argument or `nil`, this task returns `false` and logs "no candidate"; T9 fills it in. Any other type returns `false`. Every failure logs its reason and changes nothing.
- **Files:** `src/main.cpp`, `flake.nix`, `meson.build`
- **Verify:** BUILD, STATIC, plus:
  - `nix build .#default && test -e result/lib/libislé.so` (AC2);
  - `git diff a013ddb -- flake.nix` shows one added line, `pkgs.lua5_5` (AC6);
  - NESTED, with a floating window on workspace 2 put into the minimized state by the STAND-IN: after `eval 'hl.plugin.isle.restore("<address>")'`, `clients -j` shows workspace 2, no origin tag, `"floating": true`, and `activeworkspace` is 2 (AC17);
  - the same with the origin set to a workspace that does not exist: the window lands on the active workspace (AC18);
  - the STAND-IN with two origin tags (`:2` and `:9`): after `restore("<address>")`, `clients -j` shows no origin tag;
  - `restore("0xdeadbeef")`, `restore(42)` and `restore` on an untagged window: `clients -j` is unchanged (AC20);
  - after `hyprctl -i <instance> reload`, `restore("<address>")` still works (AC22).
- **Review:** read fully
- **Depends on:** T7
- **Parallel:** no
- **Status:** dropped (owner decision; never started). See "Restore stays in the owner's shell" under "Decisions after planning".

#### T9. Restore the last-minimized window when no address is given

- **Branch:** `feat/minimize-restore`
- **What and why:** Add the minimize record: a fixed array of at least 64 weak window references with a sequence number, where overflow drops the oldest. Minimize writes a record; `restore()` with no argument picks, among mapped windows on `special:minimized` with an origin tag, the one minimized most recently, with unrecorded windows ranking oldest in window-list order. `PLUGIN_EXIT` clears the record. The record and its only reader land together because an unused static procedure fails the build.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED, then:
  - three windows put into the minimized state by the STAND-IN (no records): three `restore()` calls restore them in window-list order, and a fourth changes nothing;
  - `plugin unload`, `plugin load`, `plugin unload` through `hyprctl -i <instance>`: the instance still answers, `decorations` shows no "Islé" after unload, and a floating window opened after the second load shows it once (AC23).
  - The order by record (AC19) needs Minimize clicks; see open question 3.
- **Review:** read fully
- **Depends on:** T8
- **Parallel:** no
- **Status:** dropped (owner decision; never started). Its unload-cycle check (AC23) moves to the final acceptance pass.

### Branch `feat/no-bar-tag`

#### T10. Show no bar on windows tagged `no-isle-decoration`

- **Branch:** `feat/no-bar-tag`, from `main`
- **What and why:** Apps such as Chrome, Firefox and Zed draw their own title bar, so Islé's bar is redundant on them. The owner tags those windows with a Hyprland window rule (`tag = "+no-isle-decoration"`), and Islé treats a tagged window exactly like a tiled one. This is a new feature, added by the owner after the spec; it is not in `SPEC.md`.
  - Add one procedure that answers "does this window show a title bar": the window is floating and does not carry the tag. Read the tag at the boundary with `w->m_ruleApplicator->m_tagKeeper.isTagged("no-isle-decoration")`; the non-strict form also matches the `no-isle-decoration*` that a rule stores.
  - Use it in the three places that test `isFloating()` today: `getPositioningInfo` (height `HEIGHT + GAP` or 0), `draw` (early return) and the hover handler. `IsleWindowFlag_Floating` keeps its meaning of "reserve the bar's height", or is renamed if that reads better.
  - Listen to `window.updateRules` and run the same positioner recalculation as the floating-change listener, so a bar appears or disappears when a tag is added or removed at runtime. `PLUGIN_EXIT` releases the listener.
  - The tag name is a constant next to `MINIMIZED_ORIGIN_TAG_PREFIX`. No config option is added.
  - The tag has no leading `-`. Hyprland reads a leading `-` as "remove this tag" (`CTagKeeper::applyTag`), so `+no-isle-decoration` adds it and `-no-isle-decoration` removes it.
  - Mark the comment in `draw` ("tiled windows don't get a title bar") with `TODO-UPDATE-COMMENT`, since tagged windows now return early too.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, NESTED with one floating window, then:
  - `clients -j` gives the window's `at` and `size`; note them;
  - add the tag (ACTIONS, `tag = "+no-isle-decoration"`): `clients -j` shows the tag, and the window's reserved top space is gone (the owner confirms by eye that the bar is gone and no gap is left);
  - remove the tag (`-no-isle-decoration`): the bar is back;
  - a window rule over `eval` that tags a class, then a new floating window of that class: no bar from the first frame;
  - an untagged floating window and a tiled window behave as before.
  - The exact Lua form of a window rule is confirmed by the agent from `LuaBindingsConfigRules.cpp` and written here.
- **Review:** read fully
- **Depends on:** none (it touches `src/main.cpp`, so it does not run alongside T4–T9)
- **Parallel:** no
- **Status:** done (written by the owner, committed on `main` after T4)
- **Summary:** `window_exists_and_is_floating_and_is_not_tagged_to_hide_isle_title_bar` replaces the three `isFloating()` tests, and a `window.updateRules` listener runs the same positioner recalculation as the floating-change listener.
  The tag in the code is `no-isle-decorations` (plural), not the `no-isle-decoration` this task's text uses.
- **Verify (result):** BUILD passes on top of T4. The NESTED steps were not run by an agent.
- **Review findings:** the adversarial review read the code against Hyprland's source without running it. Left as they are (owner decision):
  - the rules listener recalculates positioning but damages nothing, so a bar may not repaint when a tag is removed by rule re-evaluation instead of the `tag` action (not confirmed at runtime);
  - Hyprland sends no `updateRules` for a hidden or unmapped window, so a tag changed while hidden is seen only at the next resize or float toggle;
  - `isTagged` builds two heap strings per call and now runs on every mouse move, draw and positioning request, and `updateRules` also fires on focus, title, fullscreen and workspace changes;
  - `test/hyprland.lua` tags no window, and the Lua form of a window rule was not written down.

### Branch `feat/double-click-fill`

#### T12. Fill the monitor's work area on a double click of the bar, and restore on the next

There is no T11; the owner chose the number.

- **Branch:** `feat/double-click-fill`, from `main`
- **What and why:** A double click on the bar makes a floating window take all the space its monitor offers, and the next double click puts it back where it was. This is a new feature, added by the owner after the spec. `SPEC.md` lists "double-click to maximize" as out of scope; this task supersedes that line.
  - **Decided by the owner:**
    - The fill is not fullscreen and not Hyprland's maximize. The window stays an ordinary floating window that Islé moves and resizes. The Maximize slot is unchanged.
    - The area is the monitor's work area: the monitor minus the space panels reserve. No outer gaps are kept.
    - The double-click delay is 400 ms.
    - If a filled window is moved or resized by hand, the next double click fills again (and saves the extent it had at that moment). Restore happens only while the window is still filled.
  - **What counts as a double click:** two left-button presses on the title area of the same bar (the part of the bar that is not a slot), the second at most 400 ms after the first. Time comes from the button event's `timeMs`; subtract as `uint32_t` so a wrapped clock still works. A press on a slot, or with another button, is never part of a double click. After a double click the stored press time is cleared, so a third quick press starts a new count.
  - **The first press** behaves as today: focus, raise, begin a move drag. **The second press** runs the fill or restore and begins no drag.
  - **Fill:**
    - Take the work area of the window's monitor with `logicalBoxMinusReserved()`.
    - Shrink it by the window's reserved decoration extents (`w->getFullWindowReservedArea()`, which includes Islé's `HEIGHT + GAP` at the top), so the bar and the window together cover the work area and the bar stays on screen.
    - Save the window's current goal position and size, then apply the new ones with `Config::Actions::move(position, false, w)` and `Config::Actions::resize(size, false, w)`.
    - Read the goal position and size back after applying and store them as the filled extent. A client with a maximum size may end up smaller than asked; comparing against what it actually got keeps restore working for it.
  - **Restore:** the window is "still filled" when its current goal position and size equal the stored filled extent. Then the second double click applies the saved extent the same way and clears the state. Otherwise it fills as above.
  - **State:** plain fields on the decoration: the last title press time, the saved extent, the filled extent, and whether they are set. They die with the window. Nothing is added to `PLUGIN_EXIT`.
  - **Do nothing** when the window is fullscreen or maximized (`move` and `resize` refuse a fullscreen window; the agent confirms whether that test also covers maximized, and adds a check if it does not). A tiled or tagged window has no bar, so it cannot be double clicked.
  - The delay is a constant next to the other sizes. No config option is added.
  - Mark the comment above the drag code in `onInputOnDeco` with `TODO-UPDATE-COMMENT` if the change makes it outdated.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC. The behaviour needs real clicks, so the rest is the owner at the pointer on the nested instance (NESTED, one floating window, a panel or `hl.monitor` reserved area if one is handy):
  - note `at` and `size` from `clients -j`; double click the title area: `clients -j` shows `"floating": true`, `"fullscreen": 0`, and the bar's top edge at the top of the work area, the window's bottom, left and right edges at the work area's edges;
  - double click again: `at` and `size` are the noted values;
  - fill, drag the window a little, double click: it fills again; double click once more: it returns to where the drag left it;
  - two presses about a second apart: a plain drag start each time, no fill;
  - a double click on a slot runs the slot action as before and never fills;
  - a single press still drags the window; the Maximize slot still maximizes and restores.
  - maximize, then double click the title: nothing fills;
  - a fixed-size dialog fills as far as it can and the next double click puts it back.
  - Expected on the nested monitor (`test/hyprland.lua`: one output, `mode = "preferred"`, scale 1, no panel, default `general:border_size = 1`), with `W`×`H` its logical size from `hyprctl -i <instance> monitors -j`: reserved extents are top `HEIGHT + GAP + border = 24 + 3 + 1 = 28`, left, right and bottom `1`, so a filled window shows `"at": [1, 28]` and `"size": [W - 2, H - 29]` (plus the monitor's `x`/`y` if it is not at `0,0`). With a panel, start from the monitor's work area instead of `0, 0, W, H`.
- **Review:** read fully
- **Depends on:** none
- **Parallel:** no
- **Status:** done (on `feat/double-click-fill`; not yet built or tried with the pointer)
- **Summary:** A left press on the title area within 400 ms (`DOUBLE_CLICK_DELAY_MS`) of the previous one, timed by `SButtonEvent::timeMs`, now calls `fill_window_to_monitor_work_area_within_its_size_hints_saving_its_box_or_restore_saved_box_if_still_filled` instead of starting a drag; the first press still focuses, raises and drags.
  The fill/restore state is a plain `IsleWindowFill` (`filled`, `saved_box`, `filled_box`) on the decoration, beside `has_last_title_press`, `last_title_press_time_ms` and `last_title_press_box` (the goal box at the first press, before its drag); "still filled" and the box to save both use that first-press box, so a small drag in between cannot lose the saved extent. `last_title_press_was_fullscreen` makes a double click that began on a fullscreen or maximized window do nothing, and a Wayland client's size hints are applied to the fill box up front, so a client with a maximum size restores too. `resize_and_move_window_to_box` and `get_window_goal_box` are the boundary helpers.
- **Verify:**
  - STATIC (run on macOS in the worktree): `git diff --quiet a013ddb -- flake.lock` exited 0; the STL check printed nothing (exit 0); the comment check printed only lines already on `main` (the two old-name comments, the two `TODO-UPDATE-COMMENT` markers, `// ---`, and `// recalculate_…`). `git diff -- src | grep -E '^\+[^+]' | grep '//'` printed nothing: this task adds no comment.
  - BUILD: not run (macOS cannot build the plugin). On NixOS: `nix develop -c sh -c 'meson setup build --wipe && ninja -C build'`.
  - NESTED and the pointer checks above: not run (no Hyprland or `hyprctl` here). They are for the owner on NixOS.
- **Notes:**
  - Border: `getFullWindowReservedArea()` already includes it. `CHyprBorderDecoration::getPositioningInfo` sets `reserved = true` with `borderSize()` on all four edges, and `CDecorationPositioner` sums `desiredExtents` of every reserved decoration into `reserved`. No extra subtraction is needed; Hyprland's own maximize uses the same `pos + RESERVED.topLeft`, `size - (topLeft + bottomRight)`.
  - Maximized: `isFullscreen(w)` with no mode is `internal != FSMODE_NONE`, so it is true for a maximized window, and `move`/`resize` refuse it. With the default `binds:drag_threshold = 0`, the first press's drag un-maximizes the window at once (`DragController.cpp:115-118`), so the first press now records `isFullscreen(w)` and the second press does nothing when it was true. The guard inside the fill procedure stays: a keybind or the client can still maximize the window between the two presses.
  - Max size: on a Wayland client's commit, `CWindow::commitWindow` (`Window.cpp:1791-1794`) runs `clampWindowSize` with the backend's current `geometryHints` (not the window-rule `minSize`/`maxSize`), only when the window is not X11, not fullscreen and floating. It clamps the goal size to `[minSize or MIN_WINDOW_SIZE, maxSize or ∞]` and moves the position by half the change, keeping the centre (`WindowTarget.cpp:421-432`). The fill now does the same up front for non-X11 windows: same hints, same `Vector2D::clamp`, centred in the work area. The box then goes through the same rounding `setPositionGlobal`, so the later clamp finds the size already in range and changes nothing, and `filled_box` still matches. A clamped window ends up centred in the work area on the clamped axis. If the client changes its hints in the commit that answers the fill, the clamp can still move it, and the next double click fills again. X11 windows are not clamped there, so nothing changes for them.
  - Order: the default floating algorithm's `resizeTarget` keeps the centre fixed (`pos.translate(-Δ / 2)`) and does not clamp to min/max size (only `misc:float_force_onscreen` may nudge the box). So the code resizes first, then moves; `move` computes its delta from the goal position after the resize. Goal values are set synchronously (`setBox` writes the animated variables' goals).
  - Order of events confirmed: `processMouseDownNormal` calls `Keybinds::mgr()->onMouseEvent` (which runs `endDragTarget`) before `checkInputOnDecorations`; the first press's drag also ends on its release.
  - The window's monitor is `w->m_monitor.lock()`.
  - `misc:float_force_onscreen` defaults to `0`, so the expected `at`/`size` above are not nudged into the floating work area.
  - `IsleWindowFill` holds `CBox` (Hyprland's type), as `assigned_geometry` already does.
  - The "case when none of the buttons are hovered or clicked" comment is still accurate, so it is not marked.
  - `g_layoutManager->setTargetGeom(box, target)` (floats only) would set the box in one call, but has no fullscreen check; the spec's `move`/`resize` were kept.
- **Review findings (not fixed, owner informed):**
  - A floating window that still carries the pseudo flag is moved but not resized, because `CLayoutManager::resizeTarget` returns early for it.
  - A virtual pointer that sends time 0 on every event makes every second title press a double click.
  - The release of the second press may reach the client without a matching press.
  - With `misc:float_force_onscreen = 2` the fill lands offset by the gap.
  - A slot or other-button press between two title presses does not reset the count.
- **Harness:** none.
- **Open questions:**
  1. **Pointer movement between the two presses.** The rule above looks at time only. If the first press drags the window a few pixels and the second lands within 400 ms, it still counts. I recommend time only: it is simple and the window ends up filled or restored either way.
  2. **Border.** Whether `getFullWindowReservedArea()` includes Hyprland's border was not checked. If it does not, the border would sit just outside the work area. The agent checks and reports; the fix is to subtract the border size as well.
  3. **Animation.** `move` and `resize` go through the layout manager, so the change animates like any other move. If it should jump instead, say so.

### Branch `refactor/title-bar-input`

#### T13. Split the bar's button handling into plain state and named procedures

- **Branch:** `refactor/title-bar-input`, from `feat/double-click-fill` (T12 is not on `main` yet)
- **What and why:** After T12, `onInputOnDeco` does four jobs in one body with thirteen early returns: it gates the event, runs the slot press and release logic, detects the double click, and starts focus, raise and drag. Its state is six loose fields on the decoration, and the hover procedure writes one of them from outside. This task reorders that code so each job can be read on its own. It is a refactor: behaviour stays the same except for the one change listed below.
  - **State:** one plain struct (suggested name `IsleTitleBarInput`) on the decoration holds `pressed_slot`, `hovered_slot` and the title press record (`has_last_title_press`, `last_title_press_time_ms`, `last_title_press_box`, `last_title_press_was_fullscreen`). `IsleWindowFill` stays its own struct. The draw code and the hover procedure read and write the new struct.
  - **Boundary:** `onInputOnDeco` keeps only what needs Hyprland's event: the type check, the height check, the `std::any` cast, the window and true-fullscreen checks. It then converts the event to a plain struct (suggested `IsleTitleBarButtonEvent`: x inside the bar, bar width, button, pressed or released, time in ms) and calls free functions. No `std::any` or `IPointer::SButtonEvent` goes past it.
  - **Procedures:** free functions, each named for everything it does:
    - one for a button event on a slot (arm on press, run the action on a release over the armed slot, disarm otherwise);
    - one for a button event on the title area (disarm a pressed slot, then on a left press either run the fill or restore as the second press of a double click, or record the press and focus, raise and begin the move drag).
    - Do not split further than the code needs. A helper used once that only hides two lines is not wanted.
  - **Fullscreen:** the two tests mean different things and both stay. `getFullscreenModes(w).internal == FSMODE_FULLSCREEN` (the bar takes no input on a true fullscreen window) and `isFullscreen(w)` (true for maximized as well, recorded at the first title press). Give the two uses names or placement that make the difference plain to a reader without a comment.
  - **The one behaviour change:** any button press on the bar that is not the second press of a double click clears the title press record first. So a slot press, or a right or middle press, between two title presses no longer leaves the 400 ms count armed. Releases do not clear it. This closes the T12 review finding "a slot or other-button press between two title presses does not reset the count".
  - **Not in this task:**
    - The mouse-move listener stays one per decoration. Moving to a single plugin-wide listener is a separate decision for the owner.
    - The time 0 finding (a virtual pointer that sends `timeMs = 0`) stays as noted in T12. No fix is known that does not break real pointers.
    - The fill procedure and its helpers are not changed.
  - Existing comments move with their code. Mark one with `TODO-UPDATE-COMMENT` only if the change makes it wrong. Write no new comments.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC. Then the owner at the pointer on the nested instance, all of T12's pointer checks again, plus:
  - press a slot, release off it: no action, the slot is no longer shown pressed;
  - press the title, then within 400 ms right click the title, then left press the title: no fill, a plain drag start;
  - press the title, then within 400 ms click a slot: the slot action runs and a title press right after does not fill;
  - hover highlight on each slot still follows the cursor and clears when the cursor leaves the bar.
- **Review:** read fully
- **Depends on:** T12
- **Parallel:** no
- **Status:** done (on `refactor/title-bar-input`; not yet built or tried with the pointer)
- **Summary:** The six loose input fields are now one `IsleTitleBarInput` on the decoration (`last_title_press_was_fullscreen` renamed `last_title_press_was_fullscreen_or_maximized`); `onInputOnDeco` keeps the Hyprland checks (true fullscreen named `window_is_true_fullscreen`), builds an `IsleTitleBarButtonEvent` (`slot`, `button`, `pressed`, `time_ms`) and calls one of two free functions.
  `clear_title_press_record_on_press_then_arm_isle_title_bar_slot_on_left_press_or_clear_hover_and_run_its_action_on_left_release_over_it_or_disarm` handles a slot; `disarm_isle_title_bar_slot_and_clear_title_press_record_on_press_then_on_left_press_fill_or_restore_window_on_double_click_or_record_press_and_focus_raise_and_drag_window` handles the title area. Each clears `has_last_title_press` on any press, which is the one behaviour change.
- **Verify:**
  - STATIC (run on macOS in the worktree): `git diff --quiet a013ddb -- flake.lock` exited 0; the STL check printed nothing (exit 1 from grep, so the `!` form passes); the comment check printed six lines, all already present at `8f5f53a` before this task and the same set T12 reported (the two old-name comments, the two `TODO-UPDATE-COMMENT` lines, `// ---`, `// recalculate_…`); none of them is in `a013ddb` itself, they came with later commits on `main`. `git diff -- src | grep -E '^\+[^+]' | grep '//'` printed nothing: the two "case when …" comments stay on their own lines in `onInputOnDeco`, above the two calls, so they do not show as added.
  - BUILD: not run (macOS cannot build the plugin). On NixOS: `nix develop -c sh -c 'meson setup build --wipe && ninja -C build'`.
  - NESTED, T12's pointer checks and the four checks above: not run (no Hyprland or `hyprctl` here). They are for the owner on NixOS.
- **Notes:**
  - The event struct carries the slot under the cursor instead of the spec's suggested x inside the bar and bar width: those two were only used to find the slot, and the slot lookup now happens once at the boundary.
  - The two procedures take `IsleTitleBarDecoration *` (for `input`, `fill` and `damageEntire`), so they are forward-declared before the class beside the hover procedure and defined after it, as the hover procedure already was. Order of damage and slot action is unchanged (damage first).
  - The decoration's member initialiser lists all six fields of `IsleTitleBarInput` so `-Wmissing-field-initializers` (in `-Wextra`) has nothing to warn about.
  - Nothing here was compiled; the changed region was checked by eye for declaration order, types and unused names.
  - Review fix: the slot procedure was renamed to add `clear_hover_and_`, since it also clears `hovered_slot` on a left release over the armed slot.
- **Review findings (not fixed, owner informed):**
  1. The event carries the resolved slot rather than x and bar width, so `onInputOnDeco` still finds the slot and picks the procedure.
  2. Six lines pass the 120 column limit because the two procedure names cannot be wrapped.
  3. The title press record is cleared only by presses that reach the bar, so title press, click on the window body, title press within 400 ms still fills.
- **Harness:** none.

### Branch `fix/double-click-fill-box`

#### T14. Set the fill and restore box in one step, and keep the bar on screen when the window cannot shrink

- **Branch:** `fix/double-click-fill-box`, from `refactor/title-bar-input` (T12 and T13 are not on `main` yet)
- **What and why:** A second adversarial review of T12, done by reading Hyprland's source, found two bugs in how the fill applies its box. Neither was seen running, since nothing has been built yet.
  - **Bug 1, one pixel too big.** `resize_and_move_window_to_box` calls `Config::Actions::resize` then `move`. For a floating window the resize grows the box about its centre (`CDefaultFloatingAlgorithm::resizeTarget`: `pos.w += Δ; pos.translate(-Δ / 2)`), and `ITarget::setPositionGlobal` then rounds the box with `CBox::round()`, which computes `w = round(x + w - round(x))`. When the size change is odd and the intermediate `x` or `y` is negative, the position ends in .5, rounds away from zero, and the size gains a pixel. The later `move` corrects the position, not the size.
    - Fill: monitor 1920 wide at `0,0`, border 1, window at `x = 100`, `w = 801`. Target width 1918, Δ = 1117, intermediate `x = -458.5`, result `w = 1919`.
    - Saved extent lost: a Wayland client with max width 1000 at `w = 501`, `x = 100` gets goal `w = 1001`, stored as the filled box. Hyprland's own clamp on the next commit sets 1000 and shifts `x`, the "still filled" test fails, and the next double click overwrites `saved_box`.
    - Restore: on a monitor at negative global coordinates a saved width of 801 comes back as 802.
  - **Fix 1:** apply the box in one step with no centring. The candidate is `g_layoutManager->setTargetGeom(box, target)` with `w->layoutTarget()`; it is what the drag code uses to place a floating window. The agent reads it at the locked revision first and confirms:
    - it sets position and size together, with no centred resize in between, for a floating target;
    - what rounding it applies, so that the goal read back right after equals the box asked for when that box is whole numbers (round the box Islé asks for if needed, so `filled_box` and a restored `saved_box` are exact);
    - whether it has any guard of its own. It has no fullscreen check; Islé's `isFullscreen(w)` guard in the fill procedure and the first-press record already cover that, and both stay.
    - If it turns out not to fit, stop and report instead of picking another call.
    - Rename `resize_and_move_window_to_box` for what it then does. Drop the `Config::Actions` include or usings only if nothing else needs them.
  - **Bug 2, bar off screen.** When a client's minimum size is larger than the fill size, the hint clamp raises `size` above `fill_size`, `(fill_size - size) / 2.0` goes negative, and the window is centred overflowing both sides. Work area 1920×1080, min height 1200: `y = 28 + (1052 - 1200) / 2 = -46`, so the bar is above the monitor and cannot be reached to drag or restore.
  - **Fix 2:** per axis, centre only when the clamped size is smaller than the fill size. When it is larger, place the window at the top-left of the fill area on that axis, so the bar stays on screen and the overflow goes right and down.
  - **Also:** when the fill size is below `MIN_WINDOW_SIZE` on either axis (a work area smaller than the decorations), do nothing: no move, and `filled` stays as it was. Today an X11 window in that case is moved and marked filled though the resize was refused.
  - **Not in this task:** the press, drag, release, press case (kept on purpose), the stray release after the second press, fixed-size X11 dialogs, and the time 0 finding. They stay as notes under T12.
  - Write no comments. Mark an existing one with `TODO-UPDATE-COMMENT` only if the change makes it wrong.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC. Then the owner at the pointer on the nested instance, T12's checks again, plus:
  - give a floating window an odd width and height left of and above the monitor's centre (for example `at 100,100`, `size 801,601`), double click: `clients -j` shows exactly `"size": [W - 2, H - 29]` and `"at": [1, 28]`; double click again: exactly the noted `at` and `size`;
  - a client with a maximum size (a fixed-size dialog): fill, then double click again: it returns to the noted `at` and `size`;
  - a client with a minimum size larger than the monitor in one direction, if one is at hand: after the fill the bar is fully on screen.
- **Review:** read fully
- **Depends on:** T13
- **Parallel:** no
- **Status:** done (not yet built or tried with the pointer; no adversarial review was run on this task)
- **Summary:** `resize_and_move_window_to_box` is replaced by `set_floating_window_box_floored_to_whole_pixels`, one `g_layoutManager->setTargetGeom(CBox(pos.floor(), size.floor()), w->layoutTarget())`. Fill and restore both use it.
  The fill now centres only on an axis where the hint-clamped size is smaller than the fill size (`getComponentMax(Vector2D{0, 0})` on the offset), otherwise it anchors top-left. It returns before touching anything when the fill size is under `MIN_WINDOW_SIZE`. The procedure is renamed `fill_window_to_monitor_work_area_within_its_size_hints_keeping_its_bar_on_screen_saving_its_box_or_restore_saved_box_if_still_filled`.
- **Verify:**
  - STATIC (run on macOS in the worktree):
    - `git diff --quiet a013ddb -- flake.lock` exited 0.
    - The STL check printed nothing; the `!` form exited 0.
    - The comment check against `a013ddb` printed the same six lines T12 and T13 reported, all from earlier commits: the two old-name comments, the two `TODO-UPDATE-COMMENT` lines, `// ---` and `// recalculate_…`.
    - `git diff -- src | grep -E '^\+[^+]' | grep '//'` printed nothing (grep exited 1), so this task adds no comment.
  - BUILD: not run, because macOS cannot build the plugin. Nothing here has been compiled. Each Hyprland or hyprutils call was checked against the locked source: `Vector2D::floor`, `getComponentMax` and `CBox::pos`/`size` are all `const`; `CBox(Vector2D, Vector2D)` exists; `g_layoutManager` is a `UP<CLayoutManager>`; `setTargetGeom(const CBox&, SP<ITarget>)`; `layoutTarget()` returns `SP<Layout::ITarget>`.
  - NESTED, T12's pointer checks and the three checks above: not run, because there is no Hyprland or `hyprctl` here. They are for the owner on NixOS.
- **Notes:**
  - **What `setTargetGeom` does to a floating window's box** (Hyprland `11cbc6c`, hyprutils `7e1f692`):
    1. `CLayoutManager::setTargetGeom` (`layout/LayoutManager.cpp:84-89`) returns unless `target->floating()`, then forwards to `target->space()`.
    2. `CSpace::setTargetGeom` (`layout/space/Space.cpp:187-190`) forwards to the algorithm if it has one.
    3. `CAlgorithm::setTargetGeom` (`layout/algorithm/Algorithm.cpp:263-268`) returns unless the target is floating and in `m_floatingTargets`, then calls the floating algorithm. `CDefaultFloatingAlgorithm` is the only floating algorithm in the tree.
    4. `CDefaultFloatingAlgorithm::setTargetGeom` (`layout/algorithm/floating/default/DefaultFloatingAlgorithm.cpp:275-279`) calls its own `setPositionGlobal` and records the result as `lastBox`. Nothing centres the box and nothing changes its size.
    5. That `setPositionGlobal` (`:285-303`) reads `misc:float_force_onscreen`:
       - `0` (the default) copies the box unchanged;
       - `1` and `2` go through `fitBoxInWorkArea` (`:176-207`), which moves `x`/`y` only and never changes the size.
       It then calls `t->setPositionGlobal(box)`.
    6. `ITarget::setPositionGlobal` (`layout/target/Target.cpp:10-18`) stores the box and calls `CBox::round()`. That is `x = round(x)`, `w = round(x + w - round(x))` (hyprutils `src/math/Box.cpp:51-63`), so a whole-number box passes through unchanged.
    7. `CWindowTarget::setPositionGlobal` → `updatePos` (`layout/target/WindowTarget.cpp:43-90`) returns early when there is no space or workspace (`:64`) or the window is not mapped (`:75`). For a floating window that is not fullscreen (`:82`), it calls `m_window->setBox(box)` (`:83`), which sets the goals of `m_realPosition` and `m_realSize` (`desktop/view/types/GeometricMovableAnimated.cpp:43-46`, inherited by `CWindow`). It then sends one configure and updates the decorations.
    - So the goal read back right after the call is exactly the box asked for, when that box is whole numbers and `float_force_onscreen` is 0.
    - The trace covers `CWindowTarget` only. For a grouped window, `CWindow::layoutTarget()` returns the group's target (`desktop/view/window/Window.cpp:1951-1956`), whose `setPositionGlobal` was not read. The old `move`/`resize` used the same target, so this is a limit of the trace, not a new risk.
    - The path has no fullscreen and no pseudo check. Islé's `isFullscreen(w)` guards stay. `Config::Actions::center` (`config/shared/actions/ConfigActions.cpp:646-658`) and the drag end (`layout/supplementary/DragController.cpp:321`) use the same call on a floating window.
  - **Why Islé floors the box.** `setTargetGeom` alone does not close bug 1. The centring offset `(fill_size - size) / 2` can end in .5, and `CBox::round()` then moves the rounding of `x` into `w`.
    - Example: a monitor at `x = -1920`, border 1, and a client with max width 1001 give fill `x = -1919 + 458.5 = -1460.5`. That rounds to -1461, with `w = round(-1460.5 + 1001 + 1461) = 1002`, which is above the maximum again.
    - Islé floors the position and size separately before the call, so `round()` changes nothing. The same example gives `x = -1461`, `w = 1001`.
    - Flooring the size also keeps the window inside a fractional work area.
  - **Hand examples, redone** (monitor 1920×1080 at `0,0`, border 1, so the reserved extents are top 28, left, right and bottom 1, and `fill_size = (1918, 1051)`):
    - **Fill**, window at `100,100`, size `801×601`:
      - Old: Δx = 1117, intermediate `x = 100 − 558.5 = −458.5`, which rounds to −459, and `w = round(−458.5 + 1918 + 459) = 1919`. Height: Δy = 450 is even, so `h = 1051`.
      - New: box `(1, 28, 1918, 1051)`, already whole, so the goal is exactly `at 1,28`, `size 1918×1051`.
    - **Max width 1000**, window at `x = 100`, `w = 501`:
      - Old: Δ = 499, `x = −149.5`, which rounds to −150, and `w = round(1000.5) = 1001`.
      - New: `size.x = 1000`, offset `(1918 − 1000) / 2 = 459`, box `x = 460`, `w = 1000`. The commit's `clampWindowSize` finds 1000 in range and changes nothing, so `filled_box` still matches and restore works.
    - **Restore on a monitor at `x = −1920`**, filled at `x = −1919`, `w = 1918`, saved `x = −1500`, `w = 801`:
      - Old: Δ = −1117, `x = −1360.5`, which rounds to −1361, and `w = round(801.5) = 802`.
      - New: `(−1500, …, 801, …)` is set as is, so `w = 801`.
    - **Min height 1200** (bug 2):
      - The spec's figure uses 1052, but with the bottom border `fill_size.y = 1080 − 28 − 1 = 1051`, which matches T12's `H − 29`.
      - Old: `y = 28 + (1051 − 1200) / 2 = −46.5`, so the bar is above the monitor.
      - New: offset `max(−74.5, 0) = 0`, so `y = 28` and `h = 1200`. The window's 28 px of reserved decorations, the bar included, start at `y = 0` and stay on screen. The window overflows 149 px downwards.
  - `misc:float_force_onscreen = 2`:
    - With a window larger than the work area, `fitBoxInWorkArea` aligns the box's bottom with the work area's bottom, so its top goes above the screen. That undoes fix 2 under that setting.
    - Its input extents also shift an exact fill, as T12's review found. Both behaviours are Hyprland's own clamp and are not changed here.
  - **Side effects:**
    - T12's finding "a floating window that still carries the pseudo flag is moved but not resized" no longer applies. `CLayoutManager::resizeTarget`'s pseudo branch (`LayoutManager.cpp:63-79`) is no longer on the path.
    - T12's notes "Order: … resizes first, then moves" and "`setTargetGeom` … the spec's `move`/`resize` were kept" are now history.
    - `Config::Actions::resize` also cleared the window's hidden flag. A window with an Islé bar that a person can double click is not hidden, so nothing is lost.
  - The `MIN_WINDOW_SIZE` return sits after `fill_size` and before any move or write to `fill`. The restore branch above it is unchanged.
  - Two added lines pass the 120 column limit, because the renamed fill procedure's name cannot be wrapped. This is the same as T13's finding 2.
  - A possible simplification, not done because it is outside this task: `get_window_goal_box(w)` is the same as `w->geometricBox(Desktop::View::IGeometric::GEOMETRIC_GOAL)` (`GeometricMovableAnimated.cpp:26-33`), so the helper could go.
- **Harness:**
  - The cached files under `scratchpad/review/hl/` were not used as evidence. Every cited file was fetched again at the locked revision into `scratchpad/t14/`.
  - Nothing went wrong that a line in AGENTS.md would have prevented.

### Branch `chore/readme`

#### T15. Write a README

- **Branch:** `chore/readme`, from `main`
- **What and why:** The repository has no README. Someone who finds it cannot tell what Islé is, how to build it, or how to load and use it. This task adds one `README.md` at the root, written for a Hyprland user who has never seen the project.
  - **Every statement comes from the repository as it is on `main`.** Read `src/main.cpp`, `src/theme.cpp`, `src/theme.hpp`, `src/icons.hpp`, `flake.nix`, `meson.build`, `scripts/nested-hyprland.sh`, `test/hyprland.lua`, `AGENTS.md`, `SPEC.md` and `PLAN.md` first. `SPEC.md` is older than several owner decisions; where it and the code disagree, the code wins. Do not describe a feature, option, command or dispatcher that is not in the code. If something a reader needs cannot be found in the repository, leave it out and list it in Notes.
  - **Sections, in this order, each only if there is real content for it:**
    - what Islé is, in two or three sentences, and the version;
    - what it does: the bar on floating windows only, each slot and what a click on it does, dragging by the title, the double click that fills the monitor's work area and restores, minimize and its origin tag, the title text, and how colours are chosen;
    - requirements: the exact Hyprland revision the flake locks, and why a plugin built against any other Hyprland will not load;
    - building: `nix develop`, then the meson and ninja commands, and what file comes out;
    - loading the plugin in Hyprland, in the form the repository itself uses (see `test/hyprland.lua` and the nested script);
    - configuration: whatever the code actually reads (config values, the palette block, the `no-isle-decorations` tag with a window rule example in the Lua form), with defaults taken from the code;
    - trying it in a nested Hyprland with the script;
    - known limits, taken from the "Review findings" notes in `PLAN.md`, in plain words;
    - a short note for contributors that points to `AGENTS.md` and does not repeat it.
  - **Not included:** a license section (the repository has no license file; note that as an open question), badges, screenshots, a roadmap, install steps for package managers the repository does not support, and anything about how the code was written.
  - **Style:** plain language, short sentences, no marketing words, no emoji. Commands in fenced code blocks, copied from the repository, not invented. Keep it as short as the content allows.
- **Files:** `README.md` (new)
- **Verify:** STATIC (no code changes, so it must still pass). Then check the README against the repository: every command, path, option name, tag name, default value and version in it is found by `git grep` or in the named file, and list each check in Verify. Nothing can be run on macOS, so the build and load commands are checked by reading only; say so.
- **Review:** read fully
- **Depends on:** none
- **Parallel:** yes
- **Status:** done
- **Summary:** a new `README.md` has these sections: what Islé is (version 1.1), what it does, requirements, building, loading, configuration, trying it in a nested Hyprland, known limits, and contributing.
  It describes only what the code on `main` does, with defaults from `src/main.cpp` and `src/theme.cpp`. Commands are copied from the repository. The two exceptions are `hl.plugin.load` and the window rule example, whose forms come from Hyprland's source (see Notes).
- **Verify:**
  - STATIC (macOS, in the worktree):
    - `git diff --quiet a013ddb -- flake.lock` exited 0.
    - The STL check printed nothing; the `!` form exited 0.
    - The comment check printed the same six lines T12–T14 reported: two old-name comments, two `TODO-UPDATE-COMMENT` lines, `// ---` and `// recalculate_…`.
  - Each README literal was found with `git grep -F -l` (the README itself is untracked, so it does not match itself):
    - Versions: `version: '1.1'` in `meson.build`, `version = "1.1"` in `flake.nix`, `"1.1"}` in `src/main.cpp`; `v0.57.2` in `flake.nix` and `flake.lock`; `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947` in `flake.lock`; `default-linux` in `flake.nix`.
    - Sizes and limits in `src/main.cpp`: `HEIGHT = 24`, `GAP = 3`, `DOUBLE_CLICK_DELAY_MS = 400`, `MINIMIZED_ORIGIN_TAG_REMOVAL_LIMIT = 8`, `INACTIVE_ICON_ALPHA = 0.5f`.
    - Names in `src/main.cpp`: `special:minimized`, `isle-minimized-from:`, `no-isle-decorations`, `Hyprland Version Mismatch`, `ThemePaletteSlot_Base08`, `FSMODE_MAXIMIZED`, `FSMODE_FULLSCREEN`, `isX11`, `logicalBoxMinusReserved`, `getComponentMax`.
    - Palette in `src/theme.cpp`: `%s:base%02X` (upper-case `base0A`–`base0F`), and the defaults `0xFF181818, 0xFF282828`, `0xFFD8D8D8`, `0xFFAB4642`.
    - From `test/hyprland.lua`: `hl.get_config("plugin.isle.base00") ~= nil`, `0xff3c3836`, `0xffd5c4a1`, `ghostty`, `ALT + Return`, `ALT + Q`, `ALT + Escape`, `layout = "scrolling"`.
    - From `PLAN.md`, `SPEC.md` or `AGENTS.md`: `meson setup build`, `ninja -C build`, `build/libislé.so`, `result/lib/libislé.so`, `plugin load`, `plugin unload`, `getoption plugin:isle:base01`, `scripts/nested-hyprland.sh`, `hyprctl instances`, `clients -j`, `float({ action = "toggle" })`, `kill -9`, `hyprland-debug`, `misc:font_family`, `float_force_onscreen = 2`, `Window groups`.
    - Not in the repository: `hl.plugin.load`, and `hl.window_rule` with its `tag` field (see Notes).
  - Not run: the build, `nix build`, plugin loading and the nested instance. macOS cannot build or run the plugin, so these commands were checked by reading only.
- **Notes:**
  - **Loading at start.** `hl.plugin.load(path)` was read from Hyprland's source at `11cbc6c`:
    - `src/config/lua/bindings/LuaBindingsConfigRules.cpp:547-563` defines `hlPluginLoad`, and `:1377-1379` registers it as `hl.plugin.load`. It adds the path to the config's plugin list.
    - `ConfigManager.cpp:1098` passes that list to `CPluginSystem::updateConfigPlugins` (`PluginSystem.cpp:197-236`). That call loads new paths and unloads config-loaded plugins whose path is gone.
    - Not checked: whether `ecosystem:enforce_permissions` asks the user before such a load. The example config has a commented `hl.permission(…, "plugin", "allow")`.
  - **Window rule form.** It was read from Hyprland's source at `11cbc6c`:
    - `example/hyprland.lua` shows `hl.window_rule({ name = …, match = { class = … }, <effect> = … })`.
    - `src/config/lua/bindings/LuaBindingsInternal.hpp:76` lists `tag` as a window rule effect.
    - `WindowRuleApplicator.cpp:198-207` applies it as a dynamic tag.
    - In `src/helpers/TagKeeper.cpp`, `applyTag` sets the tag for `+name`, toggles it for a bare name, and stores it as `name*`. Islé's non-strict `isTagged` matches that.
    - The class in the example is a placeholder, because the repository names no app class.
  - **Left out, because the repository does not show them:**
    - A runtime tag action (`hl.dsp.window.tag`). PLAN's ACTIONS table marks its argument form as unconfirmed.
    - Re-locking to another Hyprland. The recipe in `AGENTS.md` is tied to `../Nixify`.
    - Two limits that are not PLAN review findings and that a user cannot act on: every window's mouse-move listener runs on each motion, and Hyprland never prunes its list of registered decorations (SPEC Risks).
    - A clone URL, a licence (there is no licence file: open question for the owner), and a non-Nix build.
  - **Where SPEC and the code disagree,** and the code was followed:
    - R1: the code keeps a zero-height decoration on tiled windows.
    - R5 and `lua5_5`: neither is in the code, so there is no restore.
    - SPEC lists double-click to maximize as out of scope, but the code has the fill.
    - SPEC says a window open at load "gets a bar once it becomes floating", but the code never adds one later.
    - PLAN T10's text says `no-isle-decoration`, but the code uses `no-isle-decorations`.
  - **Possibly stale statuses.** PLAN marks T12–T14 as "not yet built or tried with the pointer", but `main` has since been bumped to 1.1. The README describes the fill as the code does and does not say whether it was tried.
  - **Inferred from the code, not stated anywhere:**
    - "Fullscreen" in the README means Hyprland's true fullscreen. The bar takes no clicks there, but it still takes them on a maximized window.
    - The size-hint centring applies to non-X11 windows only, hence "Wayland window".
- **Harness:** nothing.

### Branch `refactor/remove-mode-slot`

#### T16. Remove the Mode button, leaving the title and the three control buttons

- **Branch:** `refactor/remove-mode-slot`, from `main`
- **What and why:** The owner does not want the floating icon at the left end of the bar or its toggle-floating action. The bar becomes: the title on the left, then Minimize, Maximize and Close on the right. Tiling a floating window stays possible through Hyprland's own binds; Islé no longer offers it.
  - **Slots:** remove `IsleTitleBarSlot_Mode`. The enum becomes Minimize, Maximize, Close, Count (renumbered from 0). Remove its case from `compute_isle_title_bar_slot_box` and from `run_isle_title_bar_slot_action_on_window`, and its entry from the `slot_icons` table in `draw`. The three remaining slots keep their places: the last three `BUTTON_SIZE` boxes at the right end.
  - **Title box:** it starts at `TITLE_PADDING` from the bar's left edge, where it started at `BUTTON_SIZE + TITLE_PADDING`, and its width is the bar width minus the three slots and the two paddings. The existing `IsleTitleBarSlot_Count * BUTTON_SIZE` expressions (title width, room for slots) follow the count down to three on their own; check each one still means what it says.
  - **Left corner highlight:** in `draw`, the rounded highlight with a clip box was for the two end slots, Mode and Close. Only Close is an end slot now. Remove the Mode half of that code (the `slot == IsleTitleBarSlot_Mode` test and the branch that only the left end needed) and keep Close's behaviour exactly.
  - **Drag from a filled window:** `resize_window_to_saved_size_keeping_its_top_edge_and_the_cursor_on_its_title_area_if_still_filled` keeps the cursor off the slots with `cursor_offset_min = BUTTON_SIZE` and `cursor_offset_max = size.x - 3 * BUTTON_SIZE - 1`. With no left slot the minimum becomes 0. Express the right bound through the slot count or the Minimize slot box if that is no more code, so it cannot drift from the layout again; otherwise leave the `3`.
  - **Icons (`src/icons.hpp`):** remove `IsleIcon_ModeFloating` and `IsleIcon_ModeTiled`, their point and contour arrays, and their two entries in `isle_icon_shapes`. Renumber the enum so it stays dense from 0, and keep the table in the same order as the enum. `IsleIcon_ModeTiled` was already unused.
  - **Unused code:** `werror` is on. After the removal, check that nothing is left unused: `Config::Actions::floatWindow` was only called for Mode, but the `ConfigActions.hpp` include is still needed by the other actions. `IsleWindowFlag_Active` and anything else that was already there stays as it is; this task removes only what Mode needed.
  - **Comments:** write none. If an existing comment becomes wrong, mark it with `TODO-UPDATE-COMMENT`.
  - **README.md:** update the lines that mention Mode or "four buttons": the intro, the Buttons list, the Title bullet ("between Mode and Minimize", "all four"), and the nested-instance section if it relies on the Mode button to tile a window. Do not touch "The bar uses four of them" in Configuration: that is about palette colours and is still true. Change nothing else in the README.
  - **Not in this task:** the version number, the minimize behaviour, the double click, and any new way to tile a window from the bar.
- **Files:** `src/main.cpp`, `src/icons.hpp`, `README.md`
- **Verify:** BUILD, STATIC. Then `git grep -n -i "mode" -- src README.md` and account for every hit that remains (fullscreen modes, `eDecoration…`, `mode = "preferred"` and the like are fine; any leftover of the Mode button is not). The owner at the pointer on the nested instance:
  - a floating window's bar shows the title at the left edge with padding, then Minimize, Maximize, Close; nothing at the left end;
  - a press on the far left of the bar starts a drag, and two quick presses there fill the window;
  - hover and press highlights on the three buttons look as before, Close with its rounded right corner;
  - each of the three buttons still runs its action;
  - fill a window, then press and drag its title near the left edge: it shrinks to its saved size with the cursor still on the bar;
  - a long title is cut with "…" before Minimize; a bar narrower than three buttons shows no buttons.
- **Review:** read fully
- **Depends on:** none
- **Parallel:** no
- **Status:** done (not built, not tried with the pointer; no adversarial review was run on this task)
- **Summary:** The Mode slot is gone: `IsleTitleBarSlot` is Minimize, Maximize, Close, Count (0–3), its cases, its `slot_icons` entry and the `floatWindow` call are removed, the title box starts at `TITLE_PADDING`, and the corner highlight test is `slot == IsleTitleBarSlot_Close` alone.
  The drag clamp drops `cursor_offset_min` for `fmax(0.0, …)` and its right bound is `size.x - IsleTitleBarSlot_Count * BUTTON_SIZE - 1`; `icons.hpp` loses both Mode icons (enum now Minimize, Maximize, Close, Restore, Count = 0–4); the README says three buttons and drops the Mode bullet.
- **Verify (result):** BUILD and the pointer checks: not run (macOS, no nix toolchain, no Hyprland or `hyprctl`). STATIC against `a013ddb`: `flake.lock` unchanged (also unchanged against `HEAD`); no STL containers added; the comment grep prints six lines, all already in `HEAD` (the two old-name comments above the texture procedures and the two `TODO-UPDATE-COMMENT` blocks), none from this task. `git diff -- src | grep -E '^\+[^+]' | grep '//'` prints nothing. `git grep -n -i "mode" -- src README.md` leaves three hits, all fullscreen modes: `FSMODE_MAXIMIZED` in the Maximize action and in `draw`, and `getFullscreenModes(w).internal == FSMODE_FULLSCREEN` in `onInputOnDeco`; none in the README.
  Checked by eye instead of a build: `isle_icon_shapes` has 4 entries in enum order; `slot_icons` has 3 in enum order; both `switch`es over `IsleTitleBarSlot` cover Minimize, Maximize, Close, Count; no Mode array, icon or action is left; `Config::Actions` is still used by `tag`, `moveToWorkspace`, `fullscreenWindow` and `closeWindow`. Every `IsleTitleBarSlot_Count * BUTTON_SIZE` is a `uint32_t` product subtracted from or compared with a `float` or `double`, as before, so nothing new can underflow.
- **Notes:**
  - The "Final acceptance pass" section still lists "AC9 (Mode click: the window tiles …)", which can no longer be performed. Left as it is: outside this task.
  - A saved width of exactly 96 px (three buttons) gives a right bound of -1, so the clamp returns 0 and the cursor lands on Minimize. It is the same degenerate edge as before, which happened at 128 px, not a regression.
  - Dropping `cursor_offset_min` touches the owner's latest commit (`e3528b6`); with no left slot the minimum is always 0, so the variable had no other use.
  - Minimize and Maximize slot boxes still use the literal `3 * BUTTON_SIZE` and `2 * BUTTON_SIZE`; the spec keeps their places, so they were left.
- **Harness:** nothing went wrong.

## Final acceptance pass

After T7, on `main`. No commit. The list below leaves out the criteria that the decisions after planning removed: AC7 and AC8 (floating-only decorations), and AC17, AC18, AC19, AC20 and AC22 (restore).

- **Agent:** AC1–5, AC6 read as "`git diff flake.nix` shows no change", and AC15 and AC23 on the final build.
- **Owner at the pointer, with the agent preparing the gdb and `hyprctl` commands:** AC9 (Mode click: the window tiles and Hyprland keeps running), AC10–14, AC16 and AC21.
- Record what `addressableName()` returns for the workspace in AC21's origin tag.
