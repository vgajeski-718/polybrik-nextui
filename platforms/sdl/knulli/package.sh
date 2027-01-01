#!/bin/sh
# Repacks a staged NextUI pak as a KNULLI port.
#   platforms/sdl/knulli/package.sh PAK_DIR OUT.zip
set -eu
K="$(cd "$(dirname "$0")" && pwd)"; ROOT="$(cd "$K/../../.." && pwd)"; PAK="$(cd "$1" && pwd)"
case "$2" in /*) OUT="$2" ;; *) OUT="$PWD/$2" ;; esac
T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/polybrik11/licenses"
cp "$K/PolyBrik11.sh" "$T/"
cp -R "$PAK/tracker-sdl" "$PAK/content" "$PAK/content.version" "$T/polybrik11/"
L="$T/polybrik11/licenses"
cp "$ROOT"/licenses/* "$L/"
cp "$ROOT/tracker-ce/LICENSE" "$L/Tracker-CE-LICENSE.txt"
cp "$ROOT/tracker-ce/NOTICE.md" "$L/Tracker-CE-NOTICE.md"
cp "$ROOT/tracker-ce/synth/prebuilt/LICENSE-PROPRIETARY.txt" "$L/Polyend-synth-plugins.txt"
cp "$ROOT/platforms/sdl/pak/content/Samples/PolyBrik Factory/LICENSE.txt" "$L/PolyBrik-Factory-samples.txt"
cp "$ROOT/platforms/sdl/pak/content/Patches/OpenTracker-LICENSE.txt" "$L/"
chmod +x "$T/PolyBrik11.sh" "$T/polybrik11/tracker-sdl"
rm -f "$OUT"; (cd "$T" && zip -qry "$OUT" PolyBrik11.sh polybrik11)
ls -l "$OUT"
