Firmware for [ThinkPad-Classic-Keyboard-USB-Adapter](https://github.com/bulat-chu/ThinkPad-Classic-Keyboard-USB-Adapter)

## Features

- Full ThinkPad matrix (8x16).
- TrackPoint over PS/2: Y inversion, scroll with the middle button, restart / on-off toggle on a key in the Fn layer.
- Caps Lock LED and the NumPad layer follow the host's Caps/Num Lock state.
- Power LED (GPIO32, PWM): three blinks on connect/wake, slow breathing while the host sleeps or no activity data from the host.
- While the host sleeps the matrix and the TrackPoint are switched off; only Fn and Power button can wake the computer.
- Completely working microphone and speaker mute LEDs (only on linux yet, [how to set up](https://github.com/bulat-chu/zmk-thinkpad-keyboard-rp2350b/tree/main/linux)).  
- Optional Synaptics PS/2 touchpad (variant `thinkpad_keyboard_touchpad`). Fn+F8 cycles: touchpad off, TrackPoint off and touchpad on, both off, both on.
- Optional status bar: the bezel panel of the ThinkPad X201 Tablet (variant `thinkpad_keyboard_statusbar`): four buttons, Caps/Num Lock, sleep, AC, battery, power, drive, Wi-Fi, Bluetooth and WWAN LEDs.
- Each LED can be switched off in the firmware for a keyboard without it (see below).

## What is in this repository

- `config/west.yml`: west manifest. It pins the forks that carry the changes.
- `config/boards/shields/thinkpad_keyboard/`: shield (overlay, keymap, conf).
- `config/boards/shields/thinkpad_keyboard_touchpad/`: add-on shield with the touchpad, built together with `thinkpad_keyboard`.
- `config/boards/shields/thinkpad_keyboard_statusbar/`: add-on shield with the X201 Tablet status bar, its own keymap.
- `modules/tp_kbd_led/`: own module for the keyboard (Caps Lock LED, mute LEDs, NumLock layer, power LED, sleep handling, Fn+F8 cycle).
- `linux/`: mute LEDs on Linux.
- `build.sh`: build script.

The forks (all on branch `tp-adapter`):

| Project | Fork of | What changed |
|---|---|---|
| `zmk` | zmkfirmware/zmk | matrix scan: Hi-Z columns, debounce |
| `zephyr` | zmkfirmware/zephyr | GPIO32..47 driver, faster GPIO interrupt handler |
| `hal_rpi_pico` | zephyrproject-rtos/hal_rpi_pico | longer crystal start-up delay |
| `kb_zmk_ps2_mouse_trackpoint_driver` | PS/2 TrackPoint driver | buttons, scroll, restart/toggle/sleep, on/off for Fn+F8 |

The touchpad module [zmk-old-ps2-synaptics-touchpad](https://github.com/bulat-chu/zmk-old-ps2-synaptics-touchpad) and the
status bar module [zmk-X201T-statusbar](https://github.com/bulat-chu/zmk-X201T-statusbar) are on branch `main`.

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
bash ./zmk-thinkpad-keyboard-rp2350b/build.sh --statusbar  # with the X201 Tablet status bar
bash ./zmk-thinkpad-keyboard-rp2350b/build.sh --touchpad --statusbar   # both
```

1. Hold BOOT (SW3) and either plug in the USB cable, or, if it is already plugged in, tap RESET (SW1). Then release BOOT: the drive RP2350 appears.
2. Copy `build/thinkpad_keyboard/zephyr/zmk.uf2` to that drive. Other variants are in
   `build/thinkpad_keyboard_touchpad`, `build/thinkpad_keyboard_statusbar`, `build/thinkpad_keyboard_touchpad_statusbar`.

### Upper GPIOs

| GPIO | Use |
|---|---|
| 32 | power LED |
| 33..35 | touchpad DATA, CLK, RESET (`--touchpad`) |
| 36, 37 | status bar I2C SDA, SCL (`--statusbar`) |
| the rest | spare direct inputs (row 9, not in the keymap) |

### Variant with the touchpad

`--touchpad` adds the shield `thinkpad_keyboard_touchpad` with the
[zmk-old-ps2-synaptics-touchpad](https://github.com/bulat-chu/zmk-old-ps2-synaptics-touchpad) module:
GPIO33 = DATA, GPIO34 = CLK, GPIO35 = RESET (active low). These three pins are taken out of the spare
direct inputs. Fn+F8 cycles: touchpad off, TrackPoint off and touchpad on, both off, both on.


### Variant with the status bar

`--statusbar` adds the shield `thinkpad_keyboard_statusbar` with the module
[zmk-X201T-statusbar](https://github.com/bulat-chu/zmk-X201T-statusbar) (in `zmk-modules/` after `west update`; its README has the details):
the bezel panel of the ThinkPad X201 Tablet. Its ATmega48 (I2C address 0x10, 1 MHz) is read with
software I2C at about 40 kHz on GPIO36 = SDA (panel PC4) and GPIO37 = SCL (panel PC5); the panel
is powered from 3.3 V; 4.7 kOhm pull-ups to 3.3 V on SDA and SCL are recommended.
The INT line of the panel is not used. GPIO33..37 are taken out of the spare direct inputs (also
without the touchpad: the overlay cannot see which shields are built; edit `kscan_hi` in the
status bar overlay to get GPIO33..35 back).

- Buttons (keymap `thinkpad_keyboard_statusbar.keymap`, row 10): tablet menu = F17, lock = C_AL_LOCK
  (XF86ScreenSaver), rotate = F18, undo arrow = F19. While the host sleeps the panel is not polled,
  so these buttons do not wake it (Fn and Power do).
- LEDs: Caps Lock and Num Lock follow the keyboard LEDs of the host. Power, sleep, AC, battery
  green/orange, drive activity, Wi-Fi, Bluetooth and WWAN are set by the PC through an own USB HID
  interface of the status bar (one vendor-defined output report; the ZMK keyboard and its LED report
  are not changed): Linux daemon in the module, [linux/](https://github.com/bulat-chu/zmk-X201T-statusbar/tree/main/linux). Without the PC daemon power is on
  while the USB host is awake and sleep while it is suspended. The interface also has a feature
  report with its protocol version (1), checked by the daemon. `CONFIG_USB_HID_DEVICE_COUNT` (2, or 3
  with the touchpad) is set in `thinkpad_keyboard/Kconfig.defconfig`;
  `CONFIG_X201T_STATUSBAR_HOST_LEDS=n` drops the interface.
- While the host sleeps only the sleep LED is lit, blinking 2 s on / 2 s off
  (`CONFIG_X201T_STATUSBAR_SLEEP_BLINK*`; `..._POWER_LEDS_IN_SLEEP=y` keeps AC / battery on too).
- At power-up, as soon as the panel answers, every LED lights alone once, one after the other
  (`CONFIG_X201T_STATUSBAR_BOOT_TEST`; not after the host wakes up).
- Power, drive, Wi-Fi, Bluetooth and WWAN go to free ATmega pins PD5, PD2, PD7, PD6, PD4 (TP8, TP11,
  TP9, MLF pin 10, TP7) wired to the LEDs at the panel connector, and need the patched panel
  firmware ([panel-firmware/](https://github.com/bulat-chu/zmk-X201T-statusbar/tree/main/panel-firmware) of the module: register 0x84, bit = 1 = on;
  the wiring polarity is in the panel firmware). With the original panel firmware these five LEDs
  just stay dark.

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
3. Changes to the shield or to `tp_kbd_led` are edited here and committed in this repository.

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
