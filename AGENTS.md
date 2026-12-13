# Islé

A Hyprland plugin: a floating, island-style title bar. The user drives
design — no fixed architecture or roadmap; implement each change as guided,
and ask when direction is unclear.

## Code

- Never write comments in the code; the user writes them. If a change makes an
  existing comment outdated, prefix it so it shows up in the diff:
  ```cpp
  // TODO-UPDATE-COMMENT: <reason>
  // ---
  ```
- Write C-style C++ in the manner of Casey Muratori: C99 at heart — plain
  structs, free functions, imperative and procedural code.
- Reach past C99 only for templates and operator overloading, and only where
  they earn their place.
- In Islé's own code: no member functions, constructors/destructors,
  inheritance, virtuals, exceptions, or STL containers.
- Hyprland's plugin API is modern C++ (classes, smart pointers, `std::`
  types). Touch it only at the boundary where Islé talks to Hyprland, and
  convert to Islé's own plain data there.
- Avoid elaborate architecture: no layers or abstractions the change doesn't need.
- Name every procedure for everything it does, even when the name gets long.

## Build

`nix develop` provides the toolchain: clang, meson, ninja, clangd.

Only Hyprland itself is a `buildInput`. Libraries its headers pull in are
added to `buildInputs` one at a time, as the build asks for them.

Hyprland and its libraries come from the `hyprland` flake input, built with
the flake's `nixos-unstable` nixpkgs. Both are locked in `flake.lock` to the
same revisions as `../Nixify` (its `hyprland` and `nixpkgs-unstable`), so the
headers are the exact build of the running Hyprland — a plugin built against
any other Hyprland will not load. Never run a plain `nix flake update`: it
moves the lock to the channel head. When Nixify's lock moves, re-lock to match:

```sh
nixify_lock=$(realpath ../Nixify/flake.lock)
rev() { nix eval --raw --impure --expr "(builtins.fromJSON (builtins.readFile $nixify_lock)).nodes.\"$1\".locked.rev"; }
nix flake lock \
  --override-input nixpkgs github:nixos/nixpkgs/$(rev nixpkgs-unstable) \
  --override-input hyprland github:hyprwm/Hyprland/$(rev hyprland)
```

The nested test Hyprland (`ISLE_HYPRLAND`) is the flake's `hyprland-debug`:
the same source as a `Debug` build with its debug info kept in the binary, for
attaching a debugger. It is not in any binary cache and builds locally.

Hyprland's headers require C++26. Meson writes
`build/compile_commands.json`, which clangd reads.

## Commits

Never commit or push unless explicitly told to.

Messages are to the point and follow `feat|chore|refactor|fix(scope): <message>`.
No Co-Authored-By or other trailers.
