#!/bin/sh
# Stages PolyBrik.pak (the 32-bit app with the Polyend synths, the release target)
# and, unless --stage-only, copies it to the device over SSH. It sits next to the 64-bit PolyBrik64.pak and never touches it.
#   platforms/sdl/pak/deploy-t32.sh [--stage-only] [build dir, default build-t32app/app] [ssh host, default $BRICK_HOST or brick]
# PAK_PLATFORM picks the NextUI platform: tg5040 (Brick / Brick Pro, the default) or tg5050 (Smart Pro S).
# Then launch "PolyBrik" from the NextUI Tools menu (never kill nextui.elf over SSH).
# SD root on the device: /mnt/SDCARD/PolyBrik (its own: T32 projects have three more instrument
# slots and stereo samples). The pak's launch.sh copies the factory content there (missing files only).
set -eu
STAGE_ONLY=0
[ "${1:-}" = "--stage-only" ] && { STAGE_ONLY=1; shift; }
ROOT="$(cd "$(dirname "$0")/../../.." && pwd)"
BUILD="${1:-$ROOT/build-t32app/app}"
HOST="${2:-${BRICK_HOST:-brick}}"   # an SSH host or alias for the device
NAME="${PAK_NAME:-PolyBrik}"   # the SD root folder has the pak's name too
CARD="${CARD:-$ROOT/build-t32app/card}"   # plugins built by t32/plugins-build.sh
PAK_PLATFORM="${PAK_PLATFORM:-tg5040}"
PAK="$ROOT/build-t32app/pak/$NAME.pak"
REMOTE="/mnt/SDCARD/Tools/$PAK_PLATFORM/$NAME.pak"
SDROOT="/mnt/SDCARD/$NAME"
STRIP="${STRIP:-${T32_PREFIX:-arm-unknown-linux-gnueabihf-}strip}"

[ -x "$BUILD/tracker-sdl" ] || { echo "no $BUILD/tracker-sdl (build with cmake/t32-armhf.cmake first)"; exit 1; }
file "$BUILD/tracker-sdl" | grep -q "ELF 32-bit.*ARM.*statically linked" || { echo "$BUILD/tracker-sdl is not a static armhf binary"; exit 1; }
rm -rf "$PAK"; mkdir -p "$PAK"
cp "$ROOT/platforms/sdl/pak/launch.sh" "$PAK/"
"$STRIP" -o "$PAK/tracker-sdl" "$BUILD/tracker-sdl"
chmod +x "$PAK/launch.sh" "$PAK/tracker-sdl"
# Factory content travels inside the pak; launch.sh copies missing files to the SD root (never overwrites).
mkdir -p "$PAK/content"
cp -R "$ROOT/tracker-ce/sd-card/System" "$PAK/content/"
cp -R "$ROOT/platforms/sdl/pak/content/Samples" "$PAK/content/"
cp -R "$ROOT/platforms/sdl/pak/content/Patches/." "$PAK/content/System/Synths/Patches/"
cp "$CARD"/Synths/*.psyn "$PAK/content/System/Synths/"
cp "$CARD"/Effects/*.ptfx "$PAK/content/System/Effects/"
cp "$ROOT/tracker-ce/synth/prebuilt/LICENSE-PROPRIETARY.txt" "$PAK/content/System/Synths/LICENSE-Polyend-plugins.txt"
find "$PAK/content" -name .gitkeep -delete
if command -v md5 >/dev/null 2>&1; then sums() { xargs -0 md5 -r; }; sum1() { md5 -q; }   # macOS
else sums() { xargs -0 md5sum | sed "s/  / /"; }; sum1() { md5sum | cut -d" " -f1; }; fi   # Linux, same result
(cd "$PAK/content" && find . -type f -print0 | LC_ALL=C sort -z | sums | sum1) > "$PAK/content.version"   # names and bytes
ls -la "$PAK"
[ "$STAGE_ONLY" = 1 ] && { echo "staged $PAK (not deployed)"; exit 0; }

ssh -o ConnectTimeout=5 "$HOST" "echo device ok" || { echo "cannot reach $HOST"; exit 1; }
ssh "$HOST" "mkdir -p '$REMOTE' '$SDROOT'"
(cd "$PAK" && COPYFILE_DISABLE=1 tar cf - .) | ssh "$HOST" "cd '$REMOTE' && tar xf -"
ssh "$HOST" "ls -la '$REMOTE' '$SDROOT'; sync"
echo "deployed: launch $NAME from the NextUI Tools menu; log at /mnt/SDCARD/.userdata/$PAK_PLATFORM/logs/$NAME.txt"
