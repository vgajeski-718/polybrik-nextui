#!/bin/bash
# PolyBrik11 launcher for KNULLI on the TrimUI Smart Pro S. Goes in /userdata/roms/ports next to the folder "polybrik11".
# Audio path and idle handling follow KhasMek's KNULLI port for the Brick (github.com/KhasMek/polybrik-KNULLI).
#
# Projects, samples and settings: /userdata/saves/polybrik11      Logs: its Logs folder, last 8 runs
# Empty files there switch things:
#   audio-period-256 / audio-period-1024   less delay / fewer clicks than the default 512 (pw-cat audio)
#   audio-direct   open the sound card directly instead of going through PipeWire
#   no-audio       no sound        no-scale   picture 1:1        log-input   log every button event
APP=polybrik11
KEEP_LOGS=8
child=""; PAUSE=""; suspended=""; AUDIO_ENV=""

log() { echo "launcher: $*"; }

state() {
    log "kernel $(uname -r), firmware $(cat /usr/share/knulli/knulli.version /usr/share/batocera/batocera.version 2>/dev/null | head -n 1)"
    log "free: $(df -h "$DATA" 2>/dev/null | tail -n 1)"
    ls -l /dev/dri /dev/snd /dev/input 2>&1
    cat /proc/asound/cards 2>&1
    grep -E '^(N|H):' /proc/bus/input/devices 2>&1
    log "who has the display open:"; cat /sys/kernel/debug/dri/0/clients 2>&1
    log "player: $(command -v pw-cat || echo 'no pw-cat')"
}

# Factory content, once per content version: the app's own files are replaced, everything else is only added.
install_content() {
    local d f rel
    [ "$(cat "$DATA/.factory-content" 2>/dev/null)" != "$(cat "$APP_DIR/content.version")" ] || return 0
    log "installing factory content"
    for d in "$APP_DIR"/content/Samples/*/; do
        rel="Samples/$(basename "$d")"
        mkdir -p "$DATA/Samples" && rm -rf "${DATA:?}/$rel" && cp -R "$APP_DIR/content/$rel" "$DATA/$rel" || return 1
    done
    while IFS= read -r f; do
        case "$f" in
            *.psyn | *.ptfx | ./System/Text/* | ./System/*.txt) ;;
            *) [ ! -e "$DATA/$f" ] || continue ;;
        esac
        mkdir -p "$DATA/$(dirname "$f")" && cp "$APP_DIR/content/$f" "$DATA/$f" || return 1
    done < <(cd "$APP_DIR/content" && find . -type f ! -path './Samples/*')
    cp "$APP_DIR/content.version" "$DATA/.factory-content"
}

# PipeWire closes the card a few seconds after the last sound; ask it to, then wait for that.
free_card() {
    local i
    if command -v pactl >/dev/null && timeout 3 pactl suspend-sink @DEFAULT_SINK@ 1 2>/dev/null; then suspended=1; fi
    for i in 1 2 3 4 5 6 7 8; do
        grep -qs -v closed /proc/asound/card"$1"/pcm0p/sub*/status || { log "card $1 is free"; return 0; }
        sleep 1
    done
    log "card $1 is still in use"
}

# Sets audio_args (and AUDIO_ENV) for one way of playing sound.
audio_mode() {
    audio_args=(); AUDIO_ENV=""
    case "$1" in
        pipewire)
            local p=512
            [ -e "$DATA/audio-period-256" ] && p=256
            [ -e "$DATA/audio-period-1024" ] && p=1024
            # the static 32-bit app cannot load PipeWire's ALSA plugin, so it feeds PipeWire's own player
            audio_args=(--audio-cmd "exec pw-cat -p --raw --rate 44100 --format s16 --channels 2 --latency $p -"
                        --audio-pipe-frames $((p + 256))) ;;
        direct)
            local card
            card="$(sed -n 's/^ *\([0-9][0-9]*\) \[audiocodec.*/\1/p' /proc/asound/cards 2>/dev/null | head -n 1)"
            AUDIO_ENV="hw:${card:-0},0"
            free_card "${card:-0}" ;;
        none) audio_args=(--no-audio) ;;
    esac
}

cleanup() {
    [ -z "$child" ] || kill -TERM "$child" 2>/dev/null
    [ -z "$PAUSE" ] || rm -f "$PAUSE"
    [ -z "$suspended" ] || timeout 3 pactl suspend-sink @DEFAULT_SINK@ 0 2>/dev/null
}

run_app() {
    if [ -n "$AUDIO_ENV" ]; then AUDIODEV="$AUDIO_ENV" "$APP_DIR/tracker-sdl" "$@" &
    else "$APP_DIR/tracker-sdl" "$@" & fi
    child=$!
    wait "$child"; rc=$?
    while kill -0 "$child" 2>/dev/null; do wait "$child"; rc=$?; done   # wait returned early on a signal
    child=""
}

main() {
    APP_DIR="$(cd "$(dirname "$0")" && pwd)/$APP"
    DATA="${POLYBRIK_DATA:-/userdata/saves/$APP}"
    mkdir -p "$DATA/Logs" || exit 1
    local run=0 f n logfile
    read -r run 2>/dev/null < "$DATA/Logs/run-counter"
    case "$run" in '' | *[!0-9]*) run=0 ;; esac
    run=$((10#$run + 1)); echo "$run" > "$DATA/Logs/run-counter"
    printf -v logfile '%s/Logs/run-%06d.log' "$DATA" "$run"
    exec >"$logfile" 2>&1
    for f in "$DATA"/Logs/run-??????.log; do
        n="${f##*/run-}"; n="${n%.log}"
        case "$n" in *[!0-9]*) continue ;; esac
        [ $((10#$n)) -gt $((run - KEEP_LOGS)) ] || rm -f "$f"
    done
    export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/var/run}"   # PipeWire's socket
    log "run $run"; state
    chmod +x "$APP_DIR/tracker-sdl" 2>/dev/null
    install_content || { log "PROBLEM: could not copy the factory content"; exit 1; }

    trap cleanup EXIT
    trap '[ -z "$child" ] || kill -TERM "$child" 2>/dev/null' TERM INT HUP
    # KNULLI dims the screen and mutes after a few idle minutes unless a .pause file exists
    mkdir -p /var/run/battery-saver 2>/dev/null && PAUSE=/var/run/battery-saver/$APP.pause && : > "$PAUSE"

    # builds without the KNULLI button table are patched test builds, which carry it under the old name
    local dev=smartpros
    grep -q -a -e smartpros-knulli "$APP_DIR/tracker-sdl" && dev=smartpros-knulli
    local args=(--sd "$DATA" --fullscreen --device "$dev") modes=() m before rc=1
    [ -e "$DATA/no-scale" ] && args+=(--no-scale)
    if grep -q -a -e '--audio-cmd' "$APP_DIR/tracker-sdl"; then   # builds from before the KNULLI port lack both
        [ -e "$DATA/log-input" ] && args+=(--log-input)
        command -v pw-cat >/dev/null && modes+=(pipewire)
    fi
    modes+=(direct none)
    [ -e "$DATA/audio-direct" ] && modes=(direct none)
    [ -e "$DATA/no-audio" ] && modes=(none)

    for m in "${modes[@]}"; do
        log "audio: $m"
        audio_mode "$m"
        while :; do
            before=$(wc -l < "$logfile")
            run_app "${args[@]}" "${audio_args[@]}"
            log "exit code $rc"
            [ "$rc" = 42 ] || break   # 42: the firmware asked to restart itself
        done
        # Only a sound device that would not open is worth another try, with the next way.
        [ "$rc" != 0 ] && tail -n +$((before + 1)) "$logfile" | grep -qE 'SDL_OpenAudioDevice:|SDL_Init:|audio (pipe|fork):' || break
    done
    exit "$rc"
}
main "$@"
