#!/usr/bin/env bash
# Build the firmware. Run from anywhere inside the west workspace.
# --touchpad as the first argument builds the variant with the Synaptics touchpad
# (shield thinkpad_keyboard_touchpad on GPIO33..35) into build/thinkpad_keyboard_touchpad.
# Other arguments go to "west build" (for example: -S zmk-usb-logging for a debug build).
set -euo pipefail

TOP="$(west topdir)"
REPO="$TOP/zmk-thinkpad-keyboard-rp2350b"

export ZEPHYR_TOOLCHAIN_VARIANT="${ZEPHYR_TOOLCHAIN_VARIANT:-gnuarmemb}"
export GNUARMEMB_TOOLCHAIN_PATH="${GNUARMEMB_TOOLCHAIN_PATH:-/usr}"
export PIP_BREAK_SYSTEM_PACKAGES="${PIP_BREAK_SYSTEM_PACKAGES:-1}"

SHIELD="thinkpad_keyboard"
BUILD_DIR="build/thinkpad_keyboard"
if [ "${1:-}" = "--touchpad" ]; then
  shift
  SHIELD="thinkpad_keyboard thinkpad_keyboard_touchpad"
  BUILD_DIR="build/thinkpad_keyboard_touchpad"
fi

cd "$TOP"
west build -p auto -d "$BUILD_DIR" -s zmk.git/app -b rpi_pico2/rp2350a/m33 "$@" -- \
  -DSHIELD="$SHIELD" \
  -DZMK_CONFIG="$REPO/config" \
  -DZMK_EXTRA_MODULES="$TOP/zmk-modules/kb_zmk_ps2_mouse_trackpoint_driver;$TOP/zmk-modules/zmk-old-ps2-synaptics-touchpad;$REPO/modules/tp_indicators"

echo
echo "Firmware: $TOP/$BUILD_DIR/zephyr/zmk.uf2"
