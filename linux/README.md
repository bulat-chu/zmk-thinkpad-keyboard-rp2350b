# Mute / Mic-mute LEDs on Linux

The adapter has two LEDs for the Mute and Mic-mute keys. The firmware cannot know whether the
sound is muted, so the computer tells it: the keyboard's HID interface has two extra LED bits,
and a small script on the PC writes the current PipeWire/PulseAudio mute state to them.

| LED | HID bit | Name in the Linux kernel | Stable name (created by udev) |
|---|---|---|---|
| Speaker mute | 5, LED usage `0x09` "Mute" | `/sys/class/leds/inputN::mute` | `/run/tp-adapter/vol_mute_led` |
| Microphone mute | 6, LED usage `0x4B` "Generic Indicator" | `/sys/class/leds/inputN::misc` | `/run/tp-adapter/mic_mute_led` |

The number `N` changes whenever the adapter is re-enumerated, that is why the stable names exist.
This works on Linux only; on other systems these two LEDs stay off.

## Requirements

- Firmware built from this repository (the `zmk` fork on branch `tp-adapter` carries the HID patch;
  `CONFIG_TP_MUTE_LEDS_FROM_HOST=y` is the default).
- A kernel with `CONFIG_INPUT_LEDS=y` (check: `zcat /proc/config.gz | grep INPUT_LEDS`).
- `pactl` (package `libpulse`; PipeWire provides the server through `pipewire-pulse`).
- systemd user services.

## Install

Run these in this folder (`linux/`).

1. Check that the kernel sees the LEDs (adapter plugged in):
   ```bash
   ls /sys/class/leds | grep -E '::(mute|misc)$'
   ```
   You should see two entries, for example `input98::mute` and `input98::misc`.

2. Allow your user to write to them and create the stable names:
   ```bash
   cd ~/zmk-workspace/zmk-thinkpad-keyboard-rp2350b/linux/
   sudo install -m 644 90-tp-diag-leds.rules /etc/udev/rules.d/
   getent group leds >/dev/null || sudo groupadd -r leds
   sudo usermod -aG leds "$USER"
   sudo udevadm control --reload
   sudo udevadm trigger --subsystem-match=leds --action=add
   ```
   The rule finds the LEDs by the input device name ending in `ThinkPad Keyboard` (`DIY ThinkPad Keyboard`). If you installed it before
   the firmware was renamed (it used to match `TP-RP2350B`), install it again.

   **Log out and log in again** (the new group is applied at login). Then check:
   ```bash
   id | grep leds
   ls -l /run/tp-adapter/
   ```

3. Install the script and the service:
   ```bash
   cd ~/zmk-workspace/zmk-thinkpad-keyboard-rp2350b/linux/
   install -D -m 755 tp-mute-leds.sh ~/.local/bin/tp-mute-leds.sh
   install -D -m 644 tp-mute-leds.service ~/.config/systemd/user/tp-mute-leds.service
   systemctl --user daemon-reload
   systemctl --user enable --now tp-mute-leds.service
   systemctl --user status tp-mute-leds.service --no-pager
   ```
   The status must be `active (running)`.

   After installation reboot PC. 

## Test

```bash
echo 1 > /run/tp-adapter/vol_mute_led/brightness   # speaker LED on
sleep 1
echo 0 > /run/tp-adapter/vol_mute_led/brightness
echo 1 > /run/tp-adapter/mic_mute_led/brightness   # microphone LED on
sleep 1
echo 0 > /run/tp-adapter/mic_mute_led/brightness
```

Then mute and unmute the sound and the microphone and watch the LEDs:
```bash
wpctl set-mute @DEFAULT_AUDIO_SINK@ toggle
wpctl set-mute @DEFAULT_AUDIO_SOURCE@ toggle
```

## The keys themselves

The LEDs only mirror the state; the keys must actually change it. The Mute key sends
`XF86AudioMute`, the Mic-mute key sends `F20` (keysym `XF86AudioMicMute`). Desktop environments
usually handle both. Window managers need key bindings, for example in niri:

```kdl
binds {
    XF86AudioMute allow-when-locked=true { spawn "wpctl" "set-mute" "@DEFAULT_AUDIO_SINK@" "toggle"; }
    XF86AudioMicMute allow-when-locked=true { spawn "wpctl" "set-mute" "@DEFAULT_AUDIO_SOURCE@" "toggle"; }
}
```

## Troubleshooting

| Symptom | Check |
|---|---|
| `Permission denied` when writing to the LED | `id | grep leds`; log out and in after `usermod`; `ls -l /sys/class/leds/input*::mute/brightness` must show group `leds` |
| `/run/tp-adapter/` does not exist | udev rule not installed or not triggered; `cat /sys/class/leds/input*::mute/device/name` must end in `ThinkPad Keyboard` |
| Service fails with `status=203/EXEC` | the script is not executable: `chmod +x ~/.local/bin/tp-mute-leds.sh` |
| Writing by hand works, LEDs do not follow the sound | `pactl get-sink-mute @DEFAULT_SINK@` does not change when you press the key: the key is not bound to mute, see above; `journalctl --user -u tp-mute-leds -f` |
| LED is on when it should be off | polarity: change `GPIO_ACTIVE_LOW` / `GPIO_ACTIVE_HIGH` of `vol_mute_led` / `mic_mute_led` in `thinkpad_keyboard.overlay` and rebuild |
| No `::mute` / `::misc` files at all | the firmware was built without the zmk fork patch, or the adapter was not replugged after flashing |

## Remove

```bash
systemctl --user disable --now tp-mute-leds.service
rm ~/.config/systemd/user/tp-mute-leds.service ~/.local/bin/tp-mute-leds.sh
sudo rm /etc/udev/rules.d/90-tp-diag-leds.rules
```
