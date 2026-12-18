#!/usr/bin/env bash
# Build the mod and run the unit tests on Linux (clang-cl + lld-link + xwin, tests under Wine).
# Usage: scripts/build-linux.sh [--no-tests]
# One-time setup on the machine: see cmake/clang-cl-xwin.cmake.
set -euo pipefail
cd "$(dirname "$0")/.."
BUILD=build-linux
if [ ! -f "$BUILD/build.ninja" ]; then
  cmake -S . -B "$BUILD" -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo \
        -DCMAKE_TOOLCHAIN_FILE=cmake/clang-cl-xwin.cmake
fi
cmake --build "$BUILD"
if [ "${1:-}" != "--no-tests" ]; then
  export WINEDEBUG=-all WINEPREFIX="${WINEPREFIX:-$HOME/.wine-it}"
  (cd "$BUILD" && ctest --output-on-failure)
fi
echo "DLL: $PWD/$BUILD/dinput8.dll (PDB next to it)"
