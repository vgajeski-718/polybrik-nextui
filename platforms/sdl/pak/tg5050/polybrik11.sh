#!/bin/sh
# Puts PolyBrik11 (Tracker CE 1.1.1) on a TrimUI Smart Pro S (NextUI), or fetches its log.
#   sh polybrik11.sh install  root@DEVICE_IP   (PolyBrik11-pak.zip from the GitHub release must be in this folder)
#   sh polybrik11.sh projects root@DEVICE_IP   (copies your projects from PolyBrik; the originals stay as they are)
#   sh polybrik11.sh log      root@DEVICE_IP   (saves polybrik11-log.txt here)
# PolyBrik11 is a separate app: it lives in Tools/tg5050/PolyBrik11.pak and keeps its files in the PolyBrik11 folder
# of the SD card. This script never changes the PolyBrik app or the PolyBrik folder.
MODE="${1:-}"; HOST="${2:-}"
case "$MODE" in install|log|projects) ;; *) HOST="";; esac
[ -n "$HOST" ] || { echo "usage: sh polybrik11.sh install root@device-ip"; echo "       sh polybrik11.sh projects root@device-ip"; echo "       sh polybrik11.sh log root@device-ip"; exit 1; }
export COPYFILE_DISABLE=1
T="$(mktemp -d /tmp/pbXXXXXX)" || exit 1
r() { ssh -o ConnectTimeout=8 -o ControlMaster=auto -o ControlPath="$T/s" -o ControlPersist=60 "$HOST" "$@"; }
trap 'ssh -o ControlPath="$T/s" -O exit "$HOST" 2>/dev/null; rm -rf "$T"' EXIT
D=/mnt/SDCARD/Tools/tg5050/PolyBrik11.pak; L=/mnt/SDCARD/.userdata/tg5050/logs/PolyBrik11.txt

if [ "$MODE" = log ]; then
  { r "tail -n 300 $L; echo '== free'; free; df -h /mnt/SDCARD; ls -la $D /mnt/SDCARD/PolyBrik11" </dev/null; } >polybrik11-log.txt 2>&1
  tail -n 25 polybrik11-log.txt; echo; echo "Saved: $PWD/polybrik11-log.txt"; exit 0
fi

if [ "$MODE" = projects ]; then
  r 'A=/mnt/SDCARD/PolyBrik/Projects; B=/mnt/SDCARD/PolyBrik11/Projects
     [ -d "$A" ] || { echo "There is no PolyBrik/Projects folder on the SD card."; exit 1; }
     mkdir -p "$B"
     for p in "$A"/*; do
       [ -e "$p" ] || continue; n="$(basename "$p")"
       if [ -e "$B/$n" ]; then echo "already there, left alone: $n"; else cp -R "$p" "$B/$n" && echo "copied: $n"; fi
     done; sync' </dev/null; exit $?
fi

# The newest download, in whatever form the browser left it: zip, tar or already unpacked.
mkdir "$T/u"; GOT=""
SRC="$(ls -td PolyBrik11-pak*.zip PolyBrik11-pak*/PolyBrik11.pak.tar PolyBrik11.pak*.tar PolyBrik11-pak*/PolyBrik11.pak PolyBrik11.pak 2>/dev/null | head -n 1)"
case "$SRC" in
  *.zip) unzip -q "$SRC" -d "$T/u" && GOT="$T/u/PolyBrik11.pak"   # a release has the folder, a GitHub build a tar of it
         [ ! -f "$T/u/PolyBrik11.pak.tar" ] || tar xf "$T/u/PolyBrik11.pak.tar" -C "$T/u";;
  *.tar) tar xf "$SRC" -C "$T/u" && GOT="$T/u/PolyBrik11.pak";;
  ?*) GOT="$PWD/$SRC";;
esac
[ -n "$GOT" ] && [ -f "$GOT/tracker-sdl" ] && [ -f "$GOT/launch.sh" ] && [ -d "$GOT/content" ] || { echo "No usable PolyBrik11 download found in $PWD. Download PolyBrik11-pak from GitHub into this folder first."; exit 1; }
echo "Using $SRC"
r 'echo connected' </dev/null || { echo "Could not connect to $HOST"; exit 1; }
r 'ps | grep -q "[t]racker-sdl"' </dev/null && { echo "PolyBrik is running on the device. Quit it first (hold Select + Start), then try again."; exit 1; }
echo "Copying, this can take a minute..."
chmod +x "$GOT/tracker-sdl" "$GOT/launch.sh"
(cd "$GOT" && tar cf - .) | r "mkdir -p $D && cd $D && tar xf - && chmod +x tracker-sdl launch.sh && sync" || { echo "Copying failed"; exit 1; }
for f in tracker-sdl launch.sh content.version; do
  r "cat $D/$f" </dev/null | cmp -s - "$GOT/$f" || { echo "$f did not arrive intact. Run this again."; exit 1; }
done
echo "Installed. On the device, open Tools > PolyBrik11. The first start takes longer while it copies its samples and synths."
