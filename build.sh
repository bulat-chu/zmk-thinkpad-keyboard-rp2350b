#!/usr/bin/env bash
# Build the firmware. Run from anywhere inside the west workspace.
# Extra arguments go to "west build" (for example: -S zmk-usb-logging for a debug build).
set -euo pipefail

TOP="$(west topdir)"
REPO="$TOP/zmk-thinkpad-keyboard-rp2350b"

export ZEPHYR_TOOLCHAIN_VARIANT="${ZEPHYR_TOOLCHAIN_VARIANT:-gnuarmemb}"
export GNUARMEMB_TOOLCHAIN_PATH="${GNUARMEMB_TOOLCHAIN_PATH:-/usr}"
export PIP_BREAK_SYSTEM_PACKAGES="${PIP_BREAK_SYSTEM_PACKAGES:-1}"

cd "$TOP"
west build -p auto -d build/tp_diag -s zmk.git/app -b rpi_pico2/rp2350a/m33 "$@" -- \
  -DSHIELD=tp_diag \
  -DZMK_CONFIG="$REPO/config" \
  -DZMK_EXTRA_MODULES="$TOP/zmk-modules/kb_zmk_ps2_mouse_trackpoint_driver;$REPO/modules/tp_indicators"

echo
echo "Firmware: $TOP/build/tp_diag/zephyr/zmk.uf2"
