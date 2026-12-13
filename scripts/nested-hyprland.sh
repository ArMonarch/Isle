#!/usr/bin/env bash

config=$PWD/test/hyprland.lua

if [ -z "$ISLE_HYPRLAND" ]; then
    echo "ISLE_HYPRLAND is not set: run this inside nix develop" >&2
    exit 1
fi

"$ISLE_HYPRLAND" -c "$config" < /dev/null >/dev/null 2>&1 &
echo "pid: $!"
