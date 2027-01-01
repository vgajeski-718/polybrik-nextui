#!/bin/bash
# Runs a staged 32-bit pak under qemu-arm, headless on the simulated clock, through its main pages and a synth.
#   platforms/sdl/t32/smoke.sh PAK_DIR SCREENSHOT_DIR
set -u
SYM="${SYM:-$(dirname "$1")/../app/tracker-sdl}"   # the unstripped binary, to name the functions of a crash
where() {
sed -n 's/.*FATAL.* pc \([0-9a-f]*\) .*/0x\1/p; s/^STACK//p' /tmp/out.txt | tr ' ' '\n' | sed '/./!d' |
        xargs -r arm-none-eabi-addr2line -Cfspe "$SYM" | grep -v '^ (inl' | cut -c1-200 || true
}
P=$1; OUT=$2; mkdir -p "$OUT"; fails=0
file "$P/tracker-sdl"; md5sum "$P/tracker-sdl"
run() {   # name, keys, screenshot at ms, text that has to be on the screen ...
    local name=$1 keys=$2 at=$3 t missing=""; shift 3
    rm -rf /tmp/sd; cp -R "$P/content" /tmp/sd
    # AUDIO=1: on the real clock, with the sound in a file that must not be silent
    local sound="--no-audio --sim-clock"; [ -n "${AUDIO:-}" ] && sound="--audio-file /tmp/out.wav"
    timeout 900 qemu-arm-static -cpu max "$P/tracker-sdl" --sd /tmp/sd --device smartpros $sound --no-window --from-ready \
        --keys "$keys" --screenshot "$OUT/$name.png" --screenshot-at "$at" --screen-text --quit-after $((at + 200)) >/tmp/text.txt 2>/tmp/out.txt
    rc=$?
    for t in "$@"; do grep -qF -- "$t" /tmp/text.txt || missing="$missing '$t'"; done
    if [ -n "${AUDIO:-}" ]; then
        peak=$(python3 -c "
import array, sys
a = array.array('h', open('/tmp/out.wav', 'rb').read()[44:]); print(max(map(abs, a), default=0))")
        echo "     sound: peak $peak of 32767"; [ "$peak" -gt 500 ] || missing="$missing (sound)"
    fi
    if [ $rc = 0 ] && grep -q ': ok$' /tmp/out.txt && [ -z "$missing" ]; then echo "ok   $name"
    else echo "FAIL $name (exit $rc) missing:$missing"; tail -n 8 /tmp/out.txt; where; fails=$((fails + 1)); fi
    echo "     $(grep -E '...' /tmp/text.txt | tr '\n' '|' | cut -c1-900)"
}
M="500:pad.select:1800"; R=pad.dpad_right; D=pad.dpad_down
run pattern 200:right 1000
run instrument "$M,800:$R" 3000
S=200:fn2,700:instr:1500,1000:up,1300:up   # the last synth instrument
run synth "$S" 3000
run synth_page "$S,2600:screen1" 4000 Model
OX="$S,2600:screen1,2900:screen1,3200:screen1,3500:screen1"   # ACD, CHIP, DIRT, FAT, OXIDE
run synth_oxide "$OX" 5000 "Synth 2 (OXIDE)"
OXP="$OX,4200:screen7,5200:down,5600:screen8"   # its first factory patch
run oxide_patches "$OX,4200:screen7" 5400 "Load Patch - Synth 2 (OXIDE)" .patch
run oxide_edit "$OXP,6600:screen8" 8000 "Edit Patch" OXIDE
AUDIO=1 run oxide_sound "$OXP,7000:enter:2500" 9000 OXIDE
run synth_patches "$S,3600:screen7" 6000 "Load Patch"
run synth_edit "$S,3600:screen8" 6000 Save Init
run playback "$M,800:$R,1100:$R" 3000
run master "$M,800:$R,1100:$R,1400:$R" 3000
run song "$M,800:$D" 3000
run loader "$M,800:$D,1100:$R" 3000
L=200:sample_load,1000:enter,1500:down,2000:enter,2600:down,3000:enter,3600:down,4000:enter   # a factory loop into slot 1
run load_sample "$L" 5500 1.break_beat
run effects "$L,5000:sample_edit,6000:screen8,6300:plus10,6600:plus10" 7500 "Sample Editor"
run effect_params "$L,5000:sample_edit,6000:screen8,6300:plus10,6600:plus10,6900:screen6" 9000 Back Preview
run effect_preview "$L,5000:sample_edit,6000:screen8,6300:plus10,6600:plus10,6900:screen6,9000:screen7" 14000
PLUG="$L,5000:sample_edit,6000:screen8,6300:plus10"   # the last effect in the list loads a .ptfx plugin
for i in 1 2 3 4 5 6 7 8; do PLUG="$PLUG,$((6400 + 200 * i)):plus1"; done
run plugin_effects "$PLUG,8500:screen6" 10000 "Load Effect"
PLUG="$PLUG,8500:screen6"; for i in 1 2 3 4 5 6 7 8 9; do PLUG="$PLUG,$((9300 + 200 * i)):down"; done
run plugin_params "$PLUG,11800:screen8" 13500 "Stereo Delay" Fdbk
run plugin_preview "$PLUG,11800:screen8,13500:screen7" 15500 Playing
run plugin_list "$PLUG,11800:screen8,13500:list,13800:mod" 14300 Preset
AUDIO=1 run plugin_sound "$PLUG,11800:screen8,13500:screen7" 17000 "Stereo Delay"
run file_manager "$M,800:$D,1100:$R,1400:$R,2400:screen8" 4000 "File Manager" /System
run file "$M,800:$D,1100:$R,1400:$R" 3000
run config "$M,800:$D,1100:$R,1400:$R,1700:$R" 3000
run perform "$M,800:$D,1100:$D" 3000
run editor "$M,800:$D,1100:$D,1400:$R" 3000
run recorder "$M,800:$D,1100:$D,1400:$R,1700:$R" 3000
[ $fails = 0 ] && echo "smoke test passed" || { echo "smoke test: $fails FAILED"; exit 1; }
