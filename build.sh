#!/usr/bin/env bash
# Build the firmware. Run from anywhere inside the west workspace.
# Options (before any west arguments, in any order):
#   --touchpad    add the Synaptics touchpad (shield thinkpad_keyboard_touchpad, GPIO33..35)
#   --statusbar   add the X201 Tablet status bar panel (shield thinkpad_keyboard_statusbar,
#                 GPIO36..37) with its keymap thinkpad_keyboard_statusbar.keymap
# Build directory: build/thinkpad_keyboard[_touchpad][_statusbar].
# Other arguments go to "west build" (for example: -S zmk-usb-logging for a debug build).
set -euo pipefail

TOP="$(west topdir)"
REPO="$TOP/zmk-thinkpad-keyboard-rp2350b"
SHIELDS_DIR="$REPO/config/boards/shields"

export ZEPHYR_TOOLCHAIN_VARIANT="${ZEPHYR_TOOLCHAIN_VARIANT:-gnuarmemb}"
export GNUARMEMB_TOOLCHAIN_PATH="${GNUARMEMB_TOOLCHAIN_PATH:-/usr}"
export PIP_BREAK_SYSTEM_PACKAGES="${PIP_BREAK_SYSTEM_PACKAGES:-1}"

TOUCHPAD=0
STATUSBAR=0
while [ $# -gt 0 ]; do
  case "$1" in
    --touchpad)  TOUCHPAD=1; shift ;;
    --statusbar) STATUSBAR=1; shift ;;
    *) break ;;
  esac
done

SHIELD="thinkpad_keyboard"
BUILD_DIR="build/thinkpad_keyboard"
KEYMAP="$SHIELDS_DIR/thinkpad_keyboard/thinkpad_keyboard.keymap"
if [ "$TOUCHPAD" = 1 ]; then
  SHIELD="$SHIELD thinkpad_keyboard_touchpad"
  BUILD_DIR="${BUILD_DIR}_touchpad"
fi
if [ "$STATUSBAR" = 1 ]; then
  # must come last: its overlay takes GPIO33..37 out of the spare inputs
  SHIELD="$SHIELD thinkpad_keyboard_statusbar"
  BUILD_DIR="${BUILD_DIR}_statusbar"
  KEYMAP="$SHIELDS_DIR/thinkpad_keyboard_statusbar/thinkpad_keyboard_statusbar.keymap"
fi

# all modules are always given (each does nothing without its devicetree node); west update fetches them
for m in kb_zmk_ps2_mouse_trackpoint_driver zmk-old-ps2-synaptics-touchpad zmk-X201T-statusbar; do
  if [ ! -f "$TOP/zmk-modules/$m/zephyr/module.yml" ]; then
    echo "Module $m missing in $TOP/zmk-modules: run 'west update'" >&2
    exit 1
  fi
done

cd "$TOP"
west build -p auto -d "$BUILD_DIR" -s zmk.git/app -b rpi_pico2/rp2350a/m33 "$@" -- \
  -DSHIELD="$SHIELD" \
  -DZMK_CONFIG="$REPO/config" \
  -DKEYMAP_FILE="$KEYMAP" \
  -DZMK_EXTRA_MODULES="$TOP/zmk-modules/kb_zmk_ps2_mouse_trackpoint_driver;$TOP/zmk-modules/zmk-old-ps2-synaptics-touchpad;$REPO/modules/tp_kbd_led;$TOP/zmk-modules/zmk-X201T-statusbar"

echo
echo "Firmware: $TOP/$BUILD_DIR/zephyr/zmk.uf2"
