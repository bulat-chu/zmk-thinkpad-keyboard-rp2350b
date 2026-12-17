Firmware for [ThinkPad-Classic-Keyboard-USB-Adapter](https://github.com/bulat-chu/ThinkPad-Classic-Keyboard-USB-Adapter)

## Features

- Full ThinkPad matrix (8x16).
- TrackPoint over PS/2: Y inversion, scroll with the middle button, restart / on-off toggle on a key in the Fn layer.
- Caps Lock LED and the NumPad layer follow the host's Caps/Num Lock state.
- Power LED (GPIO32, PWM): three blinks on connect/wake, slow breathing while the host sleeps or no activity data from the host.
- While the host sleeps the matrix and the TrackPoint are switched off; only Fn and Power button can wake the computer.
- Completely working microphone and speaker mute LEDs (only on linux yet, [how to set up](https://github.com/bulat-chu/zmk-thinkpad-keyboard-rp2350b/tree/main/linux)).  

## What is in this repository

- `config/west.yml`: west manifest. It pins the forks that carry the changes.
- `config/boards/shields/tp_diag/`: shield (overlay, keymap, conf).
- `modules/tp_indicators/`: own module (Caps Lock LED, NumLock layer, power LED, sleep handling).
- `build.sh`: build script.

The forks (all on branch `tp-adapter`):

| Project | Fork of | What changed |
|---|---|---|
| `zmk` | zmkfirmware/zmk | matrix scan: Hi-Z columns, debounce |
| `zephyr` | zmkfirmware/zephyr | GPIO32..47 driver, faster GPIO interrupt handler |
| `hal_rpi_pico` | zephyrproject-rtos/hal_rpi_pico | longer crystal start-up delay |
| `kb_zmk_ps2_mouse_trackpoint_driver` | PS/2 TrackPoint driver | buttons, scroll, restart/toggle/sleep |

## Requirements

`git`, `cmake`, `ninja`, `dtc`, Python 3, `west` (`pip install west`) and the ARM GNU toolchain
(`arm-none-eabi-gcc`). The build script assumes the toolchain is in `/usr`
(override with `GNUARMEMB_TOOLCHAIN_PATH`).

## Set up the workspace

```bash
export PIP_BREAK_SYSTEM_PACKAGES="${PIP_BREAK_SYSTEM_PACKAGES:-1}"
mkdir zmk-workspace && cd zmk-workspace
west init -m https://github.com/bulat-chu/zmk-thinkpad-keyboard-rp2350b --mf config/west.yml .
west update
west zephyr-export
pip install -r zephyr/scripts/requirements-base.txt
```

## Build and flash

```bash
bash ./zmk-thinkpad-keyboard-rp2350b/build.sh            # release build
bash ./zmk-thinkpad-keyboard-rp2350b/build.sh -S zmk-usb-logging   # debug build (adds a serial log port)
bash ./zmk-thinkpad-keyboard-rp2350b/build.sh --touchpad   # with the Synaptics PS/2 touchpad
```

1. Hold BOOT (SW3) and either plug in the USB cable, or, if it is already plugged in, tap RESET (SW1). Then release BOOT: the drive RP2350 appears.
2. Copy `build/tp_diag/zephyr/zmk.uf2` (with the touchpad: `build/tp_touchpad/zephyr/zmk.uf2`) to that drive.

### Variant with the touchpad

`--touchpad` adds the shield `tp_touchpad` with the
[zmk-old-ps2-synaptics-touchpad](https://github.com/bulat-chu/zmk-old-ps2-synaptics-touchpad) module:
GPIO33 = DATA, GPIO34 = CLK, GPIO35 = RESET (active low). These three pins are taken out of the spare
direct inputs. Fn+F8 cycles: touchpad off, TrackPoint off and touchpad on, both off, both on.

## Changing something

1. Edit and commit in the right project (for example `cd zephyr && git checkout tp-adapter`), then push.
2. For reproducible builds, pin each project in `config/west.yml` to a commit SHA
   (`west list -f "{name} {sha}"`) instead of the branch name, then `west update`.
3. Changes to the shield or to `tp_indicators` are edited here and committed in this repository.

## Linux: allow the adapter to wake the computer

```bash
cd ~/zmk-workspace/zmk-thinkpad-keyboard-rp2350b/linux/
echo 'ACTION=="add", SUBSYSTEM=="usb", ATTR{product}=="TP-RP2350B-Diag", ATTR{power/wakeup}="enabled"' \
  | sudo tee /etc/udev/rules.d/90-tp-diag-wakeup.rules
sudo udevadm control --reload
```


## Credits and licenses

Based on ZMK and Zephyr (Apache-2.0/MIT) and the PS/2 TrackPoint driver by infused-kim / badjeff.
The files in this repository are GPL-3.0 (see LICENSE). The forks keep their own licenses.
