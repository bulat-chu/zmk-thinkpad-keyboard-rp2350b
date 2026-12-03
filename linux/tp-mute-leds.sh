#!/usr/bin/env bash
# Mirror the PipeWire/PulseAudio mute state to the Mute and Mic-mute LEDs of the adapter.
#   speaker mute LED : /run/tp-adapter/vol_mute_led   (kernel name inputN::mute)
#   microphone LED   : /run/tp-adapter/mic_mute_led   (kernel name inputN::misc)
# The symlinks and write access are created by 90-tp-diag-leds.rules.
# Needs: pactl (libpulse / pipewire-pulse).
set -u

LED_DIR="${TP_LED_DIR:-/run/tp-adapter}"

set_led() {  # $1 = vol_mute_led | mic_mute_led, $2 = 0 | 1
    local f="$LED_DIR/$1/brightness"
    [ -w "$f" ] && echo "$2" > "$f" 2>/dev/null
    return 0
}

is_muted() {  # $1 = sink | source
    pactl "get-$1-mute" "@DEFAULT_${1^^}@" 2>/dev/null | grep -qi "yes"
}

update() {
    if is_muted sink; then set_led vol_mute_led 1; else set_led vol_mute_led 0; fi
    if is_muted source; then set_led mic_mute_led 1; else set_led mic_mute_led 0; fi
}

coproc SUB { pactl subscribe 2>/dev/null; }
update
while true; do
    if read -r -t 5 -u "${SUB[0]}" line; then
        case "$line" in
            *sink*|*source*|*server*) update ;;
        esac
    else
        rc=$?
        if [ "$rc" -gt 128 ]; then
            update      # periodic refresh: the adapter may have been replugged or woken up
        else
            break       # pactl exited; systemd restarts the service
        fi
    fi
done
