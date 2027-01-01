#!/bin/bash
# Runs a staged 32-bit pak under qemu-arm, headless on the simulated clock, through its main pages and a synth.
#   platforms/sdl/t32/smoke.sh PAK_DIR SCREENSHOT_DIR
set -u
SYM="${SYM:-$(dirname "$1")/../tracker-sdl}"   # the unstripped binary, to name the functions of a crash
where() {
    grep -o 'FATAL.*' /tmp/out.txt | sed 's/.* pc \([0-9a-f]*\) lr \([0-9a-f]*\) .*/0x\1 0x\2/' | xargs -r llvm-symbolizer --obj="$SYM" || true
}
P=$1; OUT=$2; mkdir -p "$OUT"; fails=0
file "$P/tracker-sdl"; md5sum "$P/tracker-sdl"
run() {   # name, keys, screenshot at ms
    rm -rf /tmp/sd; cp -R "$P/content" /tmp/sd
    timeout 900 qemu-arm-static -cpu max "$P/tracker-sdl" --sd /tmp/sd --device smartpros --no-audio --no-window --sim-clock --from-ready \
        --keys "$2" --screenshot "$OUT/$1.png" --screenshot-at "$3" --quit-after $(($3 + 200)) >/tmp/out.txt 2>&1
    rc=$?
    if [ $rc = 0 ] && grep -q ': ok$' /tmp/out.txt; then echo "ok   $1"; else echo "FAIL $1 (exit $rc)"; tail -n 8 /tmp/out.txt; where; fails=$((fails + 1)); fi
}
M="500:pad.select:1800"; R=pad.dpad_right; D=pad.dpad_down
run pattern 200:right 1000
run instrument "$M,800:$R" 3000
run synth 200:fn2,700:instr:1500,1000:up,1300:up 3000
run playback "$M,800:$R,1100:$R" 3000
run master "$M,800:$R,1100:$R,1400:$R" 3000
run song "$M,800:$D" 3000
run loader "$M,800:$D,1100:$R" 3000
run file "$M,800:$D,1100:$R,1400:$R" 3000
run config "$M,800:$D,1100:$R,1400:$R,1700:$R" 3000
run perform "$M,800:$D,1100:$D" 3000
run editor "$M,800:$D,1100:$D,1400:$R" 3000
run recorder "$M,800:$D,1100:$D,1400:$R,1700:$R" 3000
[ $fails = 0 ] && echo "smoke test passed" || { echo "smoke test: $fails FAILED"; exit 1; }
