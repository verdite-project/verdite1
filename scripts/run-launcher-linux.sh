#!/usr/bin/env bash
# Run the nix-built launcher on a non-NixOS host, pointed at the host's GPU driver as run-linux.sh
# does for the game (without it no renderer opens and the game starts with its own pop-ups).
# The launcher keeps its game files in build/linux/data; delete that folder to see the first start again.
#   scripts/run-launcher-linux.sh [--launcher] [--disc IMAGE] [-- game options...]
set -euo pipefail
root="$(cd "$(dirname "$0")/.." && pwd)"
export __EGL_VENDOR_LIBRARY_DIRS="${__EGL_VENDOR_LIBRARY_DIRS:-/usr/share/glvnd/egl_vendor.d}"
export LD_LIBRARY_PATH="/usr/lib64${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
exec "$root/build/linux/verdite1-launcher" "$@"
