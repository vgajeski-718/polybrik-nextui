#!/bin/sh
# Collects the plugins for the SD card: synths (OXIDE and CHIP from source, Polyend's prebuilt ones unmodified, see
# tracker-ce/synth/prebuilt/LICENSE-PROPRIETARY.txt) and sample editor effects (from editor-fx-sdk).
# Needs python3 and arm-none-eabi-g++ 10.3-2021.10 on PATH, the compiler Tracker CE uses (GCC 13 refuses
# std::function and friends with -ffreestanding).
#   platforms/sdl/t32/plugins-build.sh [OUT, default build-t32app/card]   -> OUT/Synths, OUT/Effects
set -eu
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"; OUT="${1:-$ROOT/build-t32app/card}"
mkdir -p "$OUT/Synths" "$OUT/Effects" "$OUT/build"; OUT="$(cd "$OUT" && pwd)"
make -C "$ROOT/tracker-ce/synth-plugin-sdk" BUILD_DIR="$OUT/build" all
cp "$OUT"/build/*.psyn "$ROOT"/tracker-ce/synth/prebuilt/*.psyn "$OUT/Synths/"
cp -R "$ROOT"/tracker-ce/sd-card/System/Synths/* "$OUT/Synths/"
for f in "$ROOT"/tracker-ce/editor-fx-sdk/effects/*.c; do
    python3 "$ROOT/tracker-ce/editor-fx-sdk/ptfx_builder.py" "$f" -o "$OUT/Effects/$(basename "$f" .c).ptfx" --toolchain arm-none-eabi-
done
ls -l "$OUT/Synths" "$OUT/Effects"
