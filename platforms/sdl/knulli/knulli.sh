#!/bin/sh
# PolyBrik11 on a TrimUI Smart Pro S running KNULLI, from a Mac or Linux computer. Run it in the folder with the zip.
#   sh knulli.sh info    root@DEVICE_IP   (what the system offers; saves knulli-info.txt; changes nothing)
#   sh knulli.sh install root@DEVICE_IP   (needs PolyBrik11-knulli*.zip in this folder)
#   sh knulli.sh log     root@DEVICE_IP   (saves the newest PolyBrik11 log as knulli-log.txt)
MODE="${1:-}"; HOST="${2:-}"
case "$MODE" in info | install | log) ;; *) HOST="" ;; esac
[ -n "$HOST" ] || { sed -n '3,5s/^# *//p' "$0"; exit 1; }
export COPYFILE_DISABLE=1
T="$(mktemp -d /tmp/pbXXXXXX)" || exit 1
r() { ssh -o ConnectTimeout=8 -o ControlMaster=auto -o ControlPath="$T/s" -o ControlPersist=60 "$HOST" "$@"; }
trap 'ssh -o ControlPath="$T/s" -O exit "$HOST" 2>/dev/null; rm -rf "$T"' EXIT
r 'echo connected' </dev/null || { echo "Could not connect to $HOST"; exit 1; }
P=/userdata/roms/ports
case "$MODE" in
info)
    r 'uname -a; cat /usr/share/knulli/knulli.version /usr/share/batocera/batocera.version 2>/dev/null
       echo "== nodes"; ls -l /dev/dri /dev/snd /dev/input
       echo "== input"; cat /proc/bus/input/devices
       echo "== sound"; cat /proc/asound/cards; cat /proc/asound/card*/pcm*p/sub0/status; command -v pw-cat pactl wpctl; wpctl status
       echo "== display"; cat /sys/kernel/debug/dri/0/clients; cat /sys/kernel/debug/dri/0/state
       echo "== usb midi"; zcat /proc/config.gz | grep -E "SND_USB_AUDIO|SND_RAWMIDI|SND_SEQ|BINFMT_ELF|COMPAT="
       echo "== space"; df -h /userdata; mount | grep userdata; ls '"$P" </dev/null >knulli-info.txt 2>&1
    echo "Saved: $PWD/knulli-info.txt" ;;
log)
    r 'cd /userdata/saves/polybrik11/Logs && f=$(ls run-*.log | tail -n 1) && echo "$f" && cat "$f"' </dev/null >knulli-log.txt 2>&1
    tail -n 25 knulli-log.txt; echo; echo "Saved: $PWD/knulli-log.txt" ;;
install)
    Z="$(ls -t PolyBrik11-knulli*.zip 2>/dev/null | head -n 1)"
    [ -n "$Z" ] && unzip -q "$Z" -d "$T/u"
    [ -f "$T/u/PolyBrik11-knulli.zip" ] && unzip -q "$T/u/PolyBrik11-knulli.zip" -d "$T/u"   # as GitHub Actions wraps it
    [ -f "$T/u/PolyBrik11.sh" ] && [ -f "$T/u/polybrik11/tracker-sdl" ] ||
        { echo "No usable PolyBrik11-knulli zip in $PWD"; exit 1; }
    r 'ps | grep -q "[t]racker-sdl"' </dev/null && { echo "PolyBrik is running. Quit it first (hold Select + Start)."; exit 1; }
    echo "Copying $Z, this can take a minute..."
    (cd "$T/u" && tar cf - PolyBrik11.sh polybrik11) | r "mkdir -p $P && cd $P && tar xof - && sync" || { echo "Copying failed"; exit 1; }
    for f in PolyBrik11.sh polybrik11/tracker-sdl polybrik11/content.version; do
        r "cat $P/$f" </dev/null | cmp -s - "$T/u/$f" || { echo "$f did not arrive intact. Run this again."; exit 1; }
    done
    echo "Installed. On the device: Main Menu > Game Settings > Update Gamelists, then Ports > PolyBrik11." ;;
esac
