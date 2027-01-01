#!/bin/sh
# Collects the .psyn synth plugins: the open source ones (OXIDE, CHIP) built from synth-plugin-sdk with the
# bare-metal GNU Arm compiler, and Polyend's prebuilt ones, unmodified (synth/prebuilt/LICENSE-PROPRIETARY.txt).
# Debian / Ubuntu: gcc-arm-none-eabi libnewlib-arm-none-eabi libstdc++-arm-none-eabi-newlib python3
#   platforms/sdl/t32/psyn-build.sh OUT     -> OUT/*.psyn, OUT/Patches, OUT/Samples
set -eu
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"; mkdir -p "$1"; OUT="$(cd "$1" && pwd)"
make -C "$ROOT/tracker-ce/synth-plugin-sdk" BUILD_DIR="$OUT/build" all
cp "$OUT"/build/*.psyn "$ROOT"/tracker-ce/synth/prebuilt/*.psyn "$OUT/"
cp -R "$ROOT"/tracker-ce/sd-card/System/Synths/* "$OUT/"
ls -l "$OUT"
