#!/bin/sh
# Build Curbside for macOS. Mirrors build.bat.
#
#   ./build.sh          release build -> Curbside.app + CurbsideCLI
#   ./build.sh test     release build, then the simulation checks
#   ./build.sh smoke    release build, then the GPU integration check
#   ./build.sh run      release build, then launch the game
#   ./build.sh debug    unoptimised build -> build/macos-debug/
#   ./build.sh clean    remove the macOS build outputs
set -eu
cd "$(dirname "$0")"
ACTION="${1:-}"
CONFIG=Release
DIR=build/macos
BIN="."
if [ "$ACTION" = "debug" ]; then CONFIG=Debug; DIR=build/macos-debug; BIN="build/macos-debug"; fi
if [ "$ACTION" = "clean" ]; then
    rm -rf build/macos build/macos-debug
    rm -f CurbsideCLI Curbside-*-macos-universal.zip
    exit 0
fi
command -v cmake >/dev/null 2>&1 || { echo "CMake is required: brew install cmake, or use Xcode."; exit 1; }
if [ ! -f "$DIR/CMakeCache.txt" ]; then
    cmake -S . -B "$DIR" -DCMAKE_BUILD_TYPE="$CONFIG"
fi
cmake --build "$DIR"
case "$ACTION" in
    test)  "$BIN/CurbsideCLI" --test ;;
    smoke) "$BIN/CurbsideCLI" --smoke ;;
    run)   open "$DIR/Curbside.app" ;;
esac
