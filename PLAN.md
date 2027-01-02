# PLAN: Islé app icon in the title bar

Source of truth: `SPEC.md`. Baseline: commit `8840f2c`. Hyprland revision: `11cbc6c577b84ffb1edf4df3fc5b6128c3ae6947`.

The plan for the maximized and filled window fixes (T16–T18) was never committed. It is in the git stash "SPEC and PLAN for T16-T18". Task numbers continue from there.

## Overview

Three tasks on three stacked branches, in this order:

| Branch | Task | Covers |
|---|---|---|
| `refactor/one-texture-per-button-icon` | T19 | R1 |
| `feat/app-icon-lookup` | T20 | R2 |
| `feat/app-icon-in-title-bar` | T21 | R3, R4, R5 |

- T19 and T21 both change the texture code and `draw` in `src/main.cpp`, so they run one after another.
- T20 adds new files only and touches `meson.build`. It could run beside T19, but T21 needs both, so the branches are stacked to avoid a merge.
- Nothing in this plan was built or run. The design was checked by reading Hyprland's and hyprgraphics' headers and by looking at this machine's desktop and icon files.
- A final acceptance pass (AC7–14, owner by eye) follows T21. It produces no commit.

## Open questions

Decide these before work starts. Each has an assumed answer the tasks are written for.

1. **SPEC open question 1: one texture per window class, or per window?** Assumed: per class. Per window would remove the table from T21.
2. **SPEC open question 2: icon theme.** Assumed: `hicolor` only.
3. **SPEC open question 3: "removing the cache"** is read as the button icons' four-size cache (T19).
4. **SPEC open question 4: texture size 32.**
5. **Do the task commits count as "explicitly told"?** As before, I assume that accepting a task authorises its one commit, with no push.

## Risks

- **Unverified plan.** No command here has been run against this change. If a recipe needs adjusting, fix it in this file before going on.
- **T19 can look worse.** It is the owner's choice; AC7 decides whether it stays.
- **T20's program is only as good as this machine.** It proves the lookup on the apps installed here.
- **Stacked branches.** A change requested in review of T19 or T20 means rebasing the later ones.
- The spec's own Risks section applies unchanged.

## Verify recipes

All commands run on the NixOS machine from the repo root.

**BUILD** (every task):

```sh
nix develop -c sh -c 'meson setup build --wipe && ninja -C build'
```

A first `nix develop` in a new worktree can build Hyprland and take several minutes.

**STATIC** (every task):

```sh
git diff --quiet 8840f2c -- flake.lock flake.nix
! git diff 8840f2c -- src | grep -E '^\+' | grep -E 'std::(vector|map|unordered_map|set|list|deque)'
git diff 8840f2c -- src | grep -E '^\+[^+]' | grep '//'
```

The last command must print nothing, or only `TODO-UPDATE-COMMENT` markers and their `// ---` lines. New untracked files are not in `git diff`; run the same two greps on them directly.

**NESTED** (start a nested instance, load the plugin, get one floating window with a bar):

```sh
nix develop -c scripts/nested-hyprland.sh        # prints "pid: <pid>"
hyprctl instances                                # find the nested <instance>
hyprctl -i <instance> plugin load "$PWD/build/libislé.so"
hyprctl -i <instance> eval 'hl.exec_cmd("ghostty --gtk-single-instance=false")'
hyprctl -i <instance> eval 'hl.dispatch(hl.dsp.window.float({ action = "toggle" }))'
hyprctl -i <instance> clients -j
```

- A window open before `plugin load` has no bar. Open a new one after loading.
- After the instance exits, a second `Hyprland` process can be left behind and need `kill -9`.
- The agent cannot see the nested instance. It can confirm the plugin loaded and the window exists; the owner judges what is drawn.

## Tasks

### Branch `refactor/one-texture-per-button-icon`

#### T19. Render each button icon once at 32 px and drop the four-size cache

- **Branch:** `refactor/one-texture-per-button-icon`, from `main` (`8840f2c`)
- **What and why:** SPEC R1. The owner wants one texture size for every icon, scaled by the GPU, instead of a texture per monitor pixel size.
  - **Add** `ICON_TEXTURE_PIXEL_SIZE = 32` with the other constants.
  - **Remove** `ICON_TEXTURE_SIZES_PER_ICON`, `struct IsleIconTexture` and `isle_icon_texture_use_count`.
  - **Table:** `isle_icon_textures` becomes one `SP<Render::ITexture>` per `IsleIcon`.
  - **`get_or_create_isle_icon_texture`:** drop the `pixel_size` parameter and the search; create the texture at `ICON_TEXTURE_PIXEL_SIZE` when the slot is empty. Mark its old-name comment as `AGENTS.md` says if it no longer fits.
  - **`release_isle_icon_textures`:** one loop.
  - **`draw`:** keep `icon_pixel_size` for the box; it is no longer passed to the texture procedure.
  - `create_isle_icon_texture_from_shape` is unchanged.
  - Write no comments.
- **Files:** `src/main.cpp`
- **Verify:** BUILD, STATIC, and `! git grep -n "ICON_TEXTURE_SIZES_PER_ICON\|IsleIconTexture\|isle_icon_texture_use_count" -- src` (AC4). Then NESTED: the plugin loads and a floating window exists (AC6). Owner by eye: AC7.
- **Review:** read fully
- **Depends on:** none
- **Parallel:** no
- **Status:** done (written by the owner and committed on `main`, not on the planned branch; AC7 by eye not yet run)
- **Verify (result):** BUILD exited 0 with no warnings. STATIC passed: nothing of the old cache is left in `src`, no comments or STL containers added, flake files unchanged. Not run in a nested instance. No adversarial review was run.
- **Notes:** the commit also carries formatter rewrapping of five long signatures and the mouse-move lambda, with no change in behaviour. T20 and T21 now start from `main`.
- **Notes for the implementer:**
  - This removes more than it adds.
  - The palette-change path (`fill_isle_theme_palette_and_release_icon_textures_if_changed_on_config_reload`) must still drop the textures, because the colour is baked in.

### Branch `feat/app-icon-lookup`

#### T20. Find an app's icon file from a window class, in plain C

- **Branch:** `feat/app-icon-lookup`, from `main` (`59f7f18`, where T19 landed)
- **What and why:** SPEC R2. Hyprland cannot resolve a window class to an icon, so Islé does it from the desktop files and the `hicolor` directories. It lives in its own file with no Hyprland types so it can be tested alone.
  - **New files:** `src/app_icon.hpp` and `src/app_icon.cpp`. One public procedure, named for all it does, taking the window class, an output buffer and its capacity, and returning whether a file was found. Follow `theme.hpp` and `theme.cpp` for shape and style.
  - **Steps:** exactly SPEC R2, 1 to 5: data dirs from the environment, desktop file by name, then lower case, then the `StartupWMClass` scan; the `Icon=` line of `[Desktop Entry]`; an absolute path; then the size list under `icons/hicolor`, then `pixmaps`.
  - **Style:** `getenv`, `snprintf`, `fopen`, `fgets`, `opendir`, `readdir`, `access`, `strcasecmp`; fixed buffers of `PATH_MAX`; no allocation, no `std::string`, no STL. A value that does not fit a buffer means "not found" for that candidate.
  - **`meson.build`:** add `src/app_icon.cpp` to the source list.
  - Nothing calls the procedure yet. It has external linkage, so `werror` does not reject it as unused.
  - Write no comments.
- **Files:** `src/app_icon.hpp`, `src/app_icon.cpp`, `meson.build`
- **Verify:** BUILD, STATIC (greps also on the two new files). Then AC5: in the scratch directory, outside the repo, write a small `main` that calls the procedure for each class given on the command line and prints the path or "none"; compile it with `src/app_icon.cpp` inside `nix develop`; run it for `com.mitchellh.ghostty`, `google-chrome`, `dev.zed.Zed`, `org.qbittorrent.qBittorrent`, `firefox` and `no-such-app-class`. The first four must print a file that exists, the last must print "none". Report every line. Do not commit the program.
- **Review:** read fully
- **Depends on:** T19 (branch order only; the code does not depend on it)
- **Parallel:** no
- **Status:** done (commit `e2a382f`, merged into `main` and pushed)
- **Summary:** Added `app_icon_find_file_path_for_window_class(window_class, path, path_capacity)` in `src/app_icon.hpp` and `src/app_icon.cpp` (185 lines), following SPEC R2 steps 1–5 with no Hyprland types, no allocation and no comments.
  `src/app_icon.cpp` is added to the source list in `meson.build`. Nothing is staged or committed.
- **Verify (result):**
  - BUILD: exit 0, no warnings.
  - STATIC: flake files unchanged; all greps print nothing, also on the two new files.
  - AC5, compiled in `nix develop` with `-Wall -Wextra -Werror` and the address and undefined-behaviour sanitizers, which reported nothing:
    - `com.mitchellh.ghostty`: `/etc/profiles/per-user/<user>/share/icons/hicolor/32x32/apps/com.mitchellh.ghostty.png`
    - `google-chrome`: `/run/current-system/sw/share/icons/hicolor/32x32/apps/google-chrome.png`
    - `dev.zed.Zed`: `/etc/profiles/per-user/<user>/share/icons/hicolor/512x512/apps/zed.png`
    - `org.qbittorrent.qBittorrent`: `/etc/profiles/per-user/<user>/share/icons/hicolor/32x32/apps/qbittorrent.png`
    - `firefox`: `/run/current-system/sw/share/icons/hicolor/32x32/apps/firefox.png`
    - `no-such-app-class`: none
  - The test ran with the shell's `XDG_DATA_DIRS` (non-store entries: `~/.nix-profile/share`, `/nix/profile/share`, `~/.local/state/nix/profile/share`, `/etc/profiles/per-user/<user>/share`, `/nix/var/nix/profiles/default/share`, `/run/current-system/sw/share`). The Hyprland process's own value was not checked.
  - Extra checks with made-up data dirs, all as expected: the `StartupWMClass` scan ignoring case, lower-case file name, absolute `Icon=`, `pixmaps` fallback, trailing spaces stripped, keys in another group ignored, empty `XDG_DATA_DIRS` entries ignored; "none" for a missing absolute icon, an empty class, classes of 4090 and 5000 characters, and unset `HOME` and XDG variables; a line longer than the read buffer is skipped.
  - The test program and fixtures are outside the repo in the session scratch directory.
- **Notes:**
  - **A class or `Icon=` can name any file.** By SPEC R2, a class that starts with `/` and has no desktop file is used as an absolute path; class `/dev/zero` returns `/dev/zero`. A window sets its own class, so loading such a file in T21 could hang the compositor. See proposal P4.
  - **For T21:** the lookup is synchronous file I/O (11 ms for six classes in the sanitizer build, files probably cached; cold disk not measured). A class with no desktop file reads every desktop file. Call it once per class, not per frame.
  - **For T21:** Zed resolves to a 512x512 PNG, so large images need downscaling. SVG paths can be returned. The buffer's contents are unspecified when the procedure returns false.
  - Chrome's `Icon=` and `StartupWMClass=` are inside `[Desktop Entry]`; the rule did not need widening. Ghostty does have a `32x32` icon, contrary to the note below.
  - Interpretations: `pixmaps` is tried per data dir right after that dir's `hicolor` sizes; empty XDG variables count as unset; an empty class returns false at once.
  - If several desktop files in one directory share a `StartupWMClass`, the first in `readdir` order wins, and that order is not defined.
- **Harness:** a Bash hook rejects creating files with shell redirects or `tee`, even in the scratch directory; use the Write tool. New files should be run through `nix develop -c clang-format -i`, since `.clang-format` puts one parameter per line when a list wraps.
- **Simplified after the report, at the owner's request** (done by the orchestrator in the worktree, still unstaged):
  - `src/app_icon.cpp` went from 180 lines to 119. One helper looks a relative path up in the data dirs; the iterator struct, the variadic path helper and the directory scan are gone.
  - **Behaviour changes**, now written into SPEC R2: no `StartupWMClass` scan; the first `Icon=` line is used without tracking the group; only regular files count; a class containing `/` gets no file; the size is the outer loop, so the best size wins over the first data dir.
  - **P4 is covered** by the regular-file rule and the `/` rule.
  - **Re-verified:** BUILD exit 0, no warnings. STATIC clean. The test program, rebuilt with the sanitizers, gives the same five paths as above, plus `Firefox` → the firefox icon, `herdr-app` → `…/scalable/apps/herdr-app.svg`, `proton.vpn.app.gtk` → `…/scalable/apps/proton-vpn-logo.svg`, and "none" for `no-such-app-class`, `/dev/null`, `/dev/zero` and an empty class. The agent's made-up-directory fixtures were not rerun.
- **Review findings (handled as the owner decided: 1, 3, 5 and the leading-space gap of 6 fixed by P5 before the commit; 2 and 4 are requirements on T21; the rest left):** the adversarial review compiled `src/app_icon.cpp` with the sanitizers against a made-up data-dir tree. The seven required behaviours held in every case it ran.
  1. **A long line can give a false `Icon=` match** (`src/app_icon.cpp:59-61`, verified by running). A line over 4095 bytes arrives from `fgets` in pieces and each piece is tested as a line start. This came in with the simplification; the agent's first version handled it.
  2. **A lookup is hundreds of blocking `stat` calls** (`:85-117`, measured): 785 for a class with no icon on this machine (21 data dirs), about 1.3 ms on local disk. Acceptable only with T21's per-class cache, which the plan has.
  3. **An `Icon=` value with `/` or `..` leaves the icon directories** (`:96-102`, verified). Low: a desktop file can already name any absolute path.
  4. **The output buffer is overwritten on a false return** (by reading). T21 must use the return value only.
  5. **Range-based `for` is used four times**, which `AGENTS.md` does not allow in Islé's own code; the three static helpers lack the `app_icon_` prefix that `theme.cpp`'s statics carry.
  6. **Small gaps:** a space after `Icon=` is kept in the name; `Icon=name.svg` finds nothing; relative XDG entries are used as given; a lower-case class probes its desktop file twice.
  7. **No tests in the repo.** The task did not require them.
- **Proposed follow-up:**
  - **P4. Accept only regular files, and never take the class as a path.** Done in the simplification above.
  - **P5.** Accepted by the owner and folded into T20's commit: only a whole line that starts with `Icon=` is used, so pieces of an over-long line are skipped; an icon name that contains `/` and is not absolute gets no file; spaces after `Icon=` are skipped; the four range-based loops are index loops; the helpers carry the `app_icon_` prefix. The file is 138 lines.
  - **Re-verified after P5:** BUILD exit 0, no warnings; STATIC clean; the reviewer's own script rerun under the sanitizers, where the long-line case now gives the right icon, `Icon=../…` gives none and `Icon= sz` is found, with the other cases unchanged; the real-system test gives the same paths as before. Not reviewed a second time.
  - **For T21:** use only the procedure's return value; the buffer holds the last candidate tried when it returns false.
- **Notes for the implementer:**
  - On this machine the desktop files are in `/run/current-system/sw/share/applications` and `/etc/profiles/per-user/<user>/share/applications`, and icons are in `icons/hicolor/<size>/apps/` under the same prefixes. Ghostty's icon was seen only in `@2` size directories and `1024x1024`.
  - `google-chrome.desktop` has several groups; its `Icon=` and `StartupWMClass=` are far down the file. Whether they sit inside `[Desktop Entry]` was not checked: if reading only that group finds no `Icon=` for Chrome, report it before widening the rule.
  - Strip the trailing newline and any trailing spaces from values.
  - The files under `/run/current-system` are symlinks into the store; `access` follows them.

### Branch `feat/app-icon-in-title-bar`

#### T21. Load the app icon once per window class and draw it before the title

- **Branch:** `feat/app-icon-in-title-bar`, from `feat/app-icon-lookup`
- **From T20:** the procedure is `app_icon_find_file_path_for_window_class(window_class, path, path_capacity)` in `src/app_icon.hpp`. Trust only its return value. Call it once per class; a miss costs several hundred `stat` calls.
- **What and why:** SPEC R3, R4, R5. With the lookup in place, this loads the image, shares it between windows of the same class, and draws it.
  - **`meson.build`:** add `dependency('hyprgraphics')` next to `hyprland`.
  - **Fallback icon** (added at the owner's request): copy `/run/current-system/sw/share/icons/hicolor/32x32/apps/nix-snowflake.png` to `src/nixos_logo_32.png`, embed its bytes in the binary (C++26 `#embed` into a `static const unsigned char` array; if the compiler or meson rejects it, a byte array in a header), and load it through `Hyprgraphics::CImage`'s byte-span constructor into one texture kept in a static for the plugin's lifetime. Try creating it in `PLUGIN_INIT`, as the owner asked; if that fails or cannot be shown to work, create it on the first draw and report which. Release it in `PLUGIN_EXIT`.
  - **Table:** `APP_ICON_CACHE_SIZE = 32` entries of a plain struct: the class in a fixed `char` buffer, the texture, whether the entry is used, and a last-use counter. A class with no icon file, or a file that fails to load, is stored with the fallback texture.
  - **Get or load:** one procedure, named for all it does, that returns the texture for a class: find the entry; otherwise take a free or the least recently used one, call T20's procedure, and on a found path load it with `Hyprgraphics::CImage(path, {ICON_TEXTURE_PIXEL_SIZE, ICON_TEXTURE_PIXEL_SIZE})`, paint it with cairo into a `ICON_TEXTURE_PIXEL_SIZE` square `CAIRO_FORMAT_ARGB32` surface, scaled to fit with its aspect ratio kept and centred, and make the texture with `g_pHyprRenderer->createTexture(surface)`. Any failure gives the fallback texture.
  - **Decoration:** two new fields, the texture and a "looked up" flag. `draw` calls the get-or-load procedure when the flag is clear and sets it. A new listener on `Event::bus()->m_events.window.class_`, for its own window only, clears both and damages the bar, like the title listener.
  - **Layout:** `compute_isle_title_bar_title_box` and `isle_title_bar_has_room_for_title` take whether the icon is shown and shift and narrow the box by `ICON_SIZE + TITLE_PADDING`. Add the icon box and its room test (SPEC R4). Update every caller.
  - **Draw:** after the buttons and before the title, a `CTexPassElement` for the icon box, with the same alpha rule as the button icons.
  - **`PLUGIN_EXIT`:** release the table.
  - **README:** SPEC R5.
  - Write no comments.
- **Files:** `src/main.cpp`, `src/nixos_logo_32.png`, `meson.build`, `README.md`
- **Verify:** BUILD, STATIC. NESTED: the plugin loads, a floating ghostty window opens, and the nested instance's log shows no crash (AC6). Owner by eye: AC8–13, then AC14 on the real monitors after installing.
- **Review:** read fully
- **Depends on:** T19, T20
- **Parallel:** no
- **Status:** done (commit `c27d682`, merged into `main` and pushed; checks by eye AC7–14 not yet run)
- **Review findings:** the adversarial review worked by reading and by an out-of-tree build, with no Hyprland instance run. No blocking defect; the change matches R3, R4 and R5. Committed as it stood, with the PNG included (finding 1). Left open:
  1. **The PNG had to be tracked** or `nix build` fails on `#embed`. Handled by the commit. `nix build` itself was not run.
  2. **A hostile image file can crash the compositor.** hyprgraphics' PNG loader segfaults on a PNG wider or taller than 32767 px and throws on huge declared sizes, and nothing in `draw` catches it. It needs write access to the XDG data directories. See P7.
  3. **A client that changes its class every frame** forces a disk search in `draw` each time and churns the table. See P7.
  4. **Misses and load failures stay cached** until the plugin reloads or the entry is evicted. Follows from the spec.
  5. **"Least recently used" counts lookups, not draws.** The cost is one extra search.
  6. **`-Wno-c23-extensions` is target-wide.** It is needed for `#embed` and also silences other C23-extension warnings.
  7. **The README credit names the repository and licence but no creator.** CC BY normally asks for the creator.
  8. **No automated tests.**
  - **Intended change:** bars 144 to 167 px wide used to show a title and now show the icon without one.
  - **Confirmed by reading:** creating the texture in `PLUGIN_INIT` is safe, unload order releases everything before `dlclose`, and the embedded PNG is byte-identical to the system file.
- **Incident during NESTED:** the agent ended the nested instance with `hyprctl -i <nested> eval 'hl.dispatch(hl.dsp.exit())'`. At 11:51:06 the owner's real Hyprland session was stopped with it, and its apps (ghostty, Chrome, herdr, ProtonVPN, qBittorrent) were stopped by systemd. The user journal confirms the session target stopping at that second.
  - **Cause, by the agent's reading of Hyprland's source and the timestamps, not reproduced:** a clean exit runs `systemctl --user stop graphical-session.target` in `CCompositor::cleanEnvironment()` when the instance counts as having a session, and the nested one did.
  - **Rule until fixed:** never exit a nested instance cleanly. That includes `ALT + Escape` in `test/hyprland.lua` and probably closing its window. Kill it by pid.
  - See proposal P6.
- **Summary:** Islé now draws the app's icon before the title, loaded once per window class into a 32-entry table, with the embedded NixOS logo as the fallback.
  The title moves right and narrows to make room, and the README describes the icon and credits the logo.
- **Verify (result):**
  - BUILD: passes on the second attempt. The first failed on the two errors listed under Harness.
  - STATIC: passes. Flake files unchanged, no STL containers, no comments added.
  - NESTED (AC6): the plugin loaded, a floating ghostty window opened and was drawn, the instance stayed up, and its log had no crash lines before exit. Unloading and reloading the plugin with windows open also worked.
  - Screenshots of the nested instance, taken with `grim` from `nix shell`, in the session scratch directory: `d.png` shows ghostty with its own icon; `c.png` shows a window of class `com.example.nosuch` with the NixOS logo.
  - Not tested: dimming on an inactive window, a class change on an open window, bars too narrow for the icon or title, monitor scales other than 1, table eviction, and loading the plugin from the config at startup.
- **Notes:**
  - **Fallback in `PLUGIN_INIT`:** it works. The texture is created only there, and the screenshot shows it drawn.
  - **Logo file:** the 16-bit PNG decodes from the embedded bytes. It is an unmodified copy of the system file.
  - **`#embed`** needed `-Wno-c23-extensions` in `meson.build`, because clang 21 warns about it and `werror` is on.
  - **Difference from the entry:** the table has no separate "used" field; `last_use == 0` means the entry is free.
  - A class with no icon keeps the fallback until the plugin reloads or its entry is evicted, even if the icon is installed meanwhile.
  - The README also mentions `pixmaps`, and its `base05` row now says "button icons", because the app icon is not tinted.
  - `src/nixos_logo_32.png` is untracked, so `git diff` does not show it, and `nix build` will not see it until it is tracked. `nix build` was not run.
- **Harness:** `nix develop -c <cmd>` prints the shell banner to stdout, so `$(nix develop -c …)` captures it. `#embed` needs `-Wno-c23-extensions`. `Vector2D{uint32_t, uint32_t}` is ambiguous; cast to `double`.
- **Proposed follow-up (not dispatched, owner to decide):**
  - **P7. Harden the icon loading.** Refuse an icon file above a size limit before decoding it, and stop a window that keeps changing its class from searching the disk on every frame (for example, at most one lookup per window per second). From findings 2 and 3.
  - **P8. Name the logo's creator in the README** if the nixos-artwork repository states one.
  - **P6. Make the nested instance safe to exit.** Set `HYPRLAND_NO_SD_VARS=1` for the nested Hyprland in `scripts/nested-hyprland.sh`; Hyprland's source checks it at start and at cleanup. Not tested. Then add a line to `AGENTS.md`: never exit a nested Hyprland cleanly unless that variable is set.
- **Notes for the implementer:**
  - `CImage::cairoSurface()` returns a shared pointer to a wrapper; `->cairo()` is the `cairo_surface_t *` and `->size()` its size. Check `success()` first. The size argument only affects SVG, so a PNG arrives at its own size and must be scaled in the paint.
  - Destroy the cairo context and the surface you create, as `create_isle_icon_texture_from_shape` does.
  - The class comes from `w->metadata().appID()`. Copy it into the fixed buffer at the boundary; a class too long for the buffer gets no icon.
  - The texture procedure runs inside `draw`, where the button textures are already created, so the renderer is ready.
  - A decoration keeps its shared texture even if its table entry is later replaced. That is fine.
  - The drag-restore clamp (`resize_window_to_saved_size_…`) needs no change: the icon is not a button.
  - If `dependency('hyprgraphics')` fails to resolve or link, stop and report; do not change the flake.

## Final acceptance pass

After T21, on the tip of `feat/app-icon-in-title-bar`. No commit.

- **Agent:** AC1–6 on the final build.
- **Owner by eye:** AC7–13 in the nested instance, then AC14 on the real monitors after installing.
- Record the answer to AC7 and AC14: whether the button icons look softer than before.
