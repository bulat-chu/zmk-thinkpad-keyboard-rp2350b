Firmware for [ThinkPad-Classic-Keyboard-USB-Adapter](https://github.com/bulat-chu/ThinkPad-Classic-Keyboard-USB-Adapter)

## Features

- Full ThinkPad matrix (8x16).
- TrackPoint over PS/2: Y inversion, scroll with the middle button, restart / on-off toggle on a key in the Fn layer.
- Caps Lock LED and the NumPad layer follow the host's Caps/Num Lock state.
- Power LED (GPIO32, PWM): three blinks on connect/wake, slow breathing while the host sleeps or no activity data from the host.
- While the host sleeps the matrix and the TrackPoint are switched off; only Fn and Power button can wake the computer.
- Completely working microphone and speaker mute LEDs (only on linux yet, [how to set up](https://github.com/bulat-chu/zmk-thinkpad-keyboard-rp2350b/tree/main/linux)).  
- Optional Synaptics PS/2 touchpad (variant `thinkpad_keyboard_touchpad`). Fn+F8 cycles: touchpad off, TrackPoint off and touchpad on, both off, both on.
- Each LED can be switched off in the firmware for a keyboard without it (see below).

## What is in this repository

- `config/west.yml`: west manifest. It pins the forks that carry the changes.
- `config/boards/shields/thinkpad_keyboard/`: shield (overlay, keymap, conf).
- `config/boards/shields/thinkpad_keyboard_touchpad/`: add-on shield with the touchpad, built together with `thinkpad_keyboard`.
- `modules/tp_indicators/`: own module (Caps Lock LED, NumLock layer, power LED, sleep handling, Fn+F8 cycle).
- `build.sh`: build script.

The forks (all on branch `tp-adapter`):

| Project | Fork of | What changed |
|---|---|---|
| `zmk` | zmkfirmware/zmk | matrix scan: Hi-Z columns, debounce |
| `zephyr` | zmkfirmware/zephyr | GPIO32..47 driver, faster GPIO interrupt handler |
| `hal_rpi_pico` | zephyrproject-rtos/hal_rpi_pico | longer crystal start-up delay |
| `kb_zmk_ps2_mouse_trackpoint_driver` | PS/2 TrackPoint driver | buttons, scroll, restart/toggle/sleep, on/off for Fn+F8 |

The touchpad module [zmk-old-ps2-synaptics-touchpad](https://github.com/bulat-chu/zmk-old-ps2-synaptics-touchpad) is on branch `main`.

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
2. Copy `build/thinkpad_keyboard/zephyr/zmk.uf2` (with the touchpad: `build/thinkpad_keyboard_touchpad/zephyr/zmk.uf2`) to that drive.

### Variant with the touchpad

`--touchpad` adds the shield `thinkpad_keyboard_touchpad` with the
[zmk-old-ps2-synaptics-touchpad](https://github.com/bulat-chu/zmk-old-ps2-synaptics-touchpad) module:
GPIO33 = DATA, GPIO34 = CLK, GPIO35 = RESET (active low). These three pins are taken out of the spare
direct inputs. Fn+F8 cycles: touchpad off, TrackPoint off and touchpad on, both off, both on.

### Names on the computer

The USB product name is `ThinkPad`, the manufacturer `DIY`.
Windows and macOS show `ThinkPad`, `lsusb` shows `DIY ThinkPad`. Linux names the parts
`DIY ThinkPad Keyboard`, `DIY ThinkPad Mouse` (the TrackPoint), `DIY ThinkPad Touchpad`,
`DIY ThinkPad Consumer Control`.
The name is set by `ZMK_KEYBOARD_NAME` in `config/boards/shields/thinkpad_keyboard/Kconfig.defconfig`,
the manufacturer by `CONFIG_USB_DEVICE_MANUFACTURER` in `thinkpad_keyboard.conf`.

### Keyboard without some LEDs

Add to `config/boards/shields/thinkpad_keyboard/thinkpad_keyboard.conf` what the keyboard does not have:

```
CONFIG_TP_CAPS_LED=n        # Caps Lock LED (GPIO4)
CONFIG_TP_POWER_LED=n       # power LED (GPIO32)
CONFIG_TP_VOL_MUTE_LED=n    # speaker-mute LED (GPIO3)
CONFIG_TP_MIC_MUTE_LED=n    # microphone-mute LED (GPIO5)
CONFIG_TP_MUTE_LEDS=n       # both mute LEDs
```

The firmware then does not drive that pin. GPIO3, 4 and 5 are still set to "LED off" at start-up by
`leds_off_hog` in the overlay; remove a pin from it if it is used for something else.
The NumLock layer and the sleep handling keep working without the LEDs.

## Changing something

1. Edit and commit in the right project (for example `cd zephyr && git checkout tp-adapter`), then push.
2. For reproducible builds, pin each project in `config/west.yml` to a commit SHA
   (`west list -f "{name} {sha}"`) instead of the branch name, then `west update`.
3. Changes to the shield or to `tp_indicators` are edited here and committed in this repository.

## Linux: allow the adapter to wake the computer

```bash
cd ~/zmk-workspace/zmk-thinkpad-keyboard-rp2350b/linux/
echo 'ACTION=="add", SUBSYSTEM=="usb", ATTR{idVendor}=="1d50", ATTR{idProduct}=="615e", ATTR{product}=="ThinkPad", ATTR{power/wakeup}="enabled"' \
  | sudo tee /etc/udev/rules.d/90-tp-diag-wakeup.rules
sudo udevadm control --reload
```


## Credits and licenses

Based on ZMK and Zephyr (Apache-2.0/MIT) and the PS/2 TrackPoint driver by infused-kim / badjeff.
The files in this repository are GPL-3.0 (see LICENSE). The forks keep their own licenses.
