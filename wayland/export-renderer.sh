#!/bin/bash
set -euo pipefail
mkdir -p /renderer/{bin,lib,licenses}
install -s hy/Hyprland hy/hyprctl/hyprctl /renderer/bin/
cp -a /opt/sw/lib/libaquamarine.so* /renderer/lib/
for project in hyprland aquamarine; do
    cp "$project/LICENSE" "/renderer/licenses/$project"
done
