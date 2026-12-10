#!/usr/bin/env bash
# Xcode's C++ and Objective-C++ compiler and linker under KF_XCODE_CCACHE (scripts/package-ios.sh):
# Xcode's own clang++ through ccache, which passes a link straight through.
set -euo pipefail
exec ccache "$(xcrun -f clang++)" "$@"
