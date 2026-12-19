/*
 * Keyboard LEDs and keyboard behaviour around them (module tp_kbd_led):
 *   - Caps Lock LED (devicetree label "caps_led")
 *   - NumLock layer: layer TP_NUMLOCK_LAYER is active while host Num Lock is on
 *   - Power LED (devicetree label "power_led", hardware PWM):
 *       USB connected / host awake : steady on, after N smooth blinks on connect/wake
 *       USB host suspended         : smooth breathing
 *       no USB                     : off
 *     Connect/wake blinks are a square wave (off/on), breathing is a smooth sine.
 *   - While the USB host is suspended the Caps Lock LED is switched off; only the
 *     power LED stays active.
 *   - Speaker-mute and microphone-mute LEDs (labels "vol_mute_led", "mic_mute_led"): they follow
 *     the host (HID LED bits 5 and 6, driven by a script on the PC) or, with
 *     CONFIG_TP_MUTE_LEDS_FROM_HOST=n, toggle locally on the Mute / Mic-mute keys.
 *   - While the USB host is suspended the TrackPoint is held in reset (it cannot wake the host)
 *     and restarted when the host wakes up (needs patch_tp_sleep.py in the TrackPoint module).
 *   - While the USB host is suspended the key matrix is not scanned (kscan node label
 *     "kscan_matrix"); only the separate Fn and Power lines can wake the computer.
 * Scroll Lock has no LED on this keyboard, so nothing is driven for it.
 * Each LED is used only if its devicetree node exists and its option is on:
 * CONFIG_TP_CAPS_LED, CONFIG_TP_POWER_LED, CONFIG_TP_VOL_MUTE_LED, CONFIG_TP_MIC_MUTE_LED.
 */

#include <zephyr/kernel.h>
#include <zephyr/device.h>
#include <zephyr/init.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/kscan.h>
#include <zephyr/usb/usb_device.h>
#include <zephyr/logging/log.h>

#include <hardware/gpio.h>
#include <hardware/resets.h>
#include <hardware/structs/pwm.h>

#include <zmk/event_manager.h>
#include <zmk/events/hid_indicators_changed.h>
#include <zmk/events/usb_conn_state_changed.h>
#include <zmk/events/position_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/usb.h>
#include <zmk/hid_indicators.h>
#include <zmk/keymap.h>

#if IS_ENABLED(CONFIG_TP_SUSPEND_TRACKPOINT_OFF)
#include <zmk/input_mouse_ps2.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

/* HID LED report bits: usage Num Lock = 1, Caps Lock = 2, Scroll Lock = 3 */
#define IND_NUM_LOCK BIT(0)
#define IND_CAPS_LOCK BIT(1)
#define IND_SCROLL_LOCK BIT(2)
/* extra LED output bits added by patch_zmk_led_usages.py */
#define IND_MUTE BIT(5)     /* LED page usage 0x09: Linux LED_MUTE  (inputN::mute) */
#define IND_MIC_MUTE BIT(6) /* LED page usage 0x4B: Linux LED_MISC  (inputN::misc) */

#ifdef CONFIG_TP_OLD_LAYER_API
#define LAYER_ON(l) zmk_keymap_layer_activate(l)
#define LAYER_OFF(l) zmk_keymap_layer_deactivate(l)
#else
#define LAYER_ON(l) zmk_keymap_layer_activate(zmk_keymap_layer_index_to_id(l), false)
#define LAYER_OFF(l) zmk_keymap_layer_deactivate(zmk_keymap_layer_index_to_id(l), false)
#endif

#if IS_ENABLED(CONFIG_TP_CAPS_LED) && DT_NODE_EXISTS(DT_NODELABEL(caps_led))
#define HAVE_CAPS_LED 1
static const struct gpio_dt_spec caps_led = GPIO_DT_SPEC_GET(DT_NODELABEL(caps_led), gpios);
#endif

static bool caps_host;      /* Caps Lock state reported by the host */
static bool usb_suspended;  /* USB host is asleep: all LEDs off except the power LED */

#if DT_NODE_EXISTS(DT_NODELABEL(kscan_matrix))
#define HAVE_MATRIX 1
static const struct device *const matrix_dev = DEVICE_DT_GET(DT_NODELABEL(kscan_matrix));
static bool matrix_enabled = true;

/* No matrix scanning while the host sleeps: only Fn and Power (separate GPIOs) stay active. */
static void matrix_apply(bool suspended) {
    if (!IS_ENABLED(CONFIG_TP_SUSPEND_MATRIX_OFF) || !device_is_ready(matrix_dev)) {
        return;
    }
    if (suspended && matrix_enabled) {
        kscan_disable_callback(matrix_dev);
        matrix_enabled = false;
        LOG_DBG("Matrix scan off (USB suspended)");
    } else if (!suspended && !matrix_enabled) {
        kscan_enable_callback(matrix_dev);
        matrix_enabled = true;
        LOG_DBG("Matrix scan on");
    }
}
#endif

static void caps_led_apply(void) {
#ifdef HAVE_CAPS_LED
    gpio_pin_set_dt(&caps_led, caps_host && !usb_suspended);
#endif
}

/* ---------------------------------------------------------------- mute LEDs */

#if IS_ENABLED(CONFIG_TP_MUTE_LEDS)
#if IS_ENABLED(CONFIG_TP_VOL_MUTE_LED) && DT_NODE_EXISTS(DT_NODELABEL(vol_mute_led))
#define HAVE_VOL_LED 1
static const struct gpio_dt_spec vol_mute_led = GPIO_DT_SPEC_GET(DT_NODELABEL(vol_mute_led), gpios);
#endif
#if IS_ENABLED(CONFIG_TP_MIC_MUTE_LED) && DT_NODE_EXISTS(DT_NODELABEL(mic_mute_led))
#define HAVE_MIC_LED 1
static const struct gpio_dt_spec mic_mute_led = GPIO_DT_SPEC_GET(DT_NODELABEL(mic_mute_led), gpios);
#endif

/* These LEDs only mirror the key presses, so they can drift from the real mute state if it is
 * changed elsewhere (on screen, another keyboard). They are off while the host sleeps. */
static bool vol_muted;
static bool mic_muted;

static void mute_leds_apply(void) {
#ifdef HAVE_VOL_LED
    gpio_pin_set_dt(&vol_mute_led, vol_muted && !usb_suspended);
#endif
#ifdef HAVE_MIC_LED
    gpio_pin_set_dt(&mic_mute_led, mic_muted && !usb_suspended);
#endif
}
#else
static void mute_leds_apply(void) {}
#endif

/* ---------------------------------------------------------------- power LED */

#if IS_ENABLED(CONFIG_TP_POWER_LED) && DT_NODE_EXISTS(DT_NODELABEL(power_led))
#define HAVE_POWER_LED 1

static const struct gpio_dt_spec power_led = GPIO_DT_SPEC_GET(DT_NODELABEL(power_led), gpios);

#define LED_GPIO CONFIG_TP_POWER_LED_GPIO
#define LED_SLICE ((LED_GPIO) < 32 ? (((LED_GPIO) >> 1) & 7) : (8 + (((LED_GPIO) >> 1) & 3)))
/* PWM channel A is the even GPIO, channel B the odd one */
#define LED_CHAN_B ((LED_GPIO) & 1)
#define LED_TOP 1023

/* (1 + cos(2*pi*i/128)) / 2, squared (gamma), scaled to 0..1023. Index 0 is full brightness. */
static const uint16_t cos_gamma[128] = {
    1023, 1022, 1018, 1012, 1003,  993,  979,  964,
     947,  927,  906,  883,  858,  832,  804,  775,
     745,  715,  683,  651,  619,  586,  554,  521,
     489,  457,  426,  395,  365,  336,  308,  281,
     256,  231,  208,  186,  166,  147,  129,  112,
      97,   84,   71,   60,   51,   42,   34,   28,
      22,   17,   13,   10,    7,    5,    4,    2,
       1,    1,    0,    0,    0,    0,    0,    0,
       0,    0,    0,    0,    0,    0,    0,    1,
       1,    2,    4,    5,    7,   10,   13,   17,
      22,   28,   34,   42,   51,   60,   71,   84,
      97,  112,  129,  147,  166,  186,  208,  231,
     256,  281,  308,  336,  365,  395,  426,  457,
     489,  521,  554,  586,  619,  651,  683,  715,
     745,  775,  804,  832,  858,  883,  906,  927,
     947,  964,  979,  993, 1003, 1012, 1018, 1022
};

enum led_mode { LED_OFF, LED_WAKE, LED_ON, LED_BREATHE };

static enum led_mode led_mode = LED_OFF;
static int64_t led_mode_start;
static struct k_work_delayable led_work;

static void led_set_level(uint16_t level) {
    pwm_slice_hw_t *s = &pwm_hw->slice[LED_SLICE];
    uint32_t cc = s->cc;

    if (LED_CHAN_B) {
        cc = (cc & 0x0000ffffu) | ((uint32_t)level << 16);
    } else {
        cc = (cc & 0xffff0000u) | level;
    }
    s->cc = cc;
}

static void led_pwm_init(void) {
    reset_unreset_block_num_wait_blocking(RESET_PWM);

    pwm_slice_hw_t *s = &pwm_hw->slice[LED_SLICE];
    uint32_t csr = PWM_CH0_CSR_EN_BITS;

    s->csr = 0;
    s->div = (64u << 4); /* clk_sys / 64 / 1024 ~ 2.3 kHz carrier at 150 MHz */
    s->top = LED_TOP;
    s->cc = 0;

    if (power_led.dt_flags & GPIO_ACTIVE_LOW) {
        csr |= LED_CHAN_B ? PWM_CH0_CSR_B_INV_BITS : PWM_CH0_CSR_A_INV_BITS;
    }
    s->csr = csr;

    gpio_set_function(LED_GPIO, GPIO_FUNC_PWM);
}

static void led_set_mode(enum led_mode mode) {
    if (mode == led_mode) {
        return;
    }
    LOG_DBG("Power LED mode %d -> %d", led_mode, mode);
    led_mode = mode;
    led_mode_start = k_uptime_get();
    k_work_cancel_delayable(&led_work);

    switch (mode) {
    case LED_OFF:
        led_set_level(0);
        break;
    case LED_ON:
        led_set_level(LED_TOP);
        break;
    default:
        k_work_schedule(&led_work, K_NO_WAIT);
        break;
    }
}

static void led_work_handler(struct k_work *work) {
    const int64_t elapsed = k_uptime_get() - led_mode_start;

    if (led_mode == LED_WAKE) {
        if (elapsed >= CONFIG_TP_POWER_LED_WAKE_MS) {
            led_mode = LED_ON;
            led_set_level(LED_TOP);
            return;
        }
        /* N square-wave blinks: each period is off for the first half, on for the second,
         * so the sequence ends with the LED on (= steady on). */
        uint32_t phase = (uint32_t)(((uint64_t)elapsed * CONFIG_TP_POWER_LED_WAKE_BLINKS * 65536) /
                                    CONFIG_TP_POWER_LED_WAKE_MS) &
                         0xffff;
        led_set_level(phase < 32768 ? 0 : LED_TOP);
    } else if (led_mode == LED_BREATHE) {
        uint32_t phase =
            (uint32_t)(((uint64_t)elapsed * 65536) / CONFIG_TP_POWER_LED_BREATHE_MS) & 0xffff;
        /* start dark, rise, fall */
        led_set_level(cos_gamma[((phase >> 9) + 64) & 127]);
    } else {
        return;
    }

    k_work_schedule(&led_work, K_MSEC(20));
}

static void power_led_update(void) {
    const bool suspended = zmk_usb_get_status() == USB_DC_SUSPEND;

    if (zmk_usb_get_conn_state() == ZMK_USB_CONN_NONE) {
        led_set_mode(LED_OFF);
    } else if (suspended) {
        led_set_mode(IS_ENABLED(CONFIG_TP_POWER_LED_SUSPEND_BLINK) ? LED_BREATHE : LED_ON);
    } else if (led_mode == LED_OFF || led_mode == LED_BREATHE) {
        /* just connected or woke up */
        led_set_mode(CONFIG_TP_POWER_LED_WAKE_BLINKS > 0 ? LED_WAKE : LED_ON);
    }
}
#endif /* HAVE_POWER_LED */

/* --------------------------------------------------------------------- init */

static int tp_kbd_led_init(void) {
#ifdef HAVE_CAPS_LED
    if (!gpio_is_ready_dt(&caps_led)) {
        LOG_ERR("Caps LED GPIO not ready");
        return -ENODEV;
    }
    int err = gpio_pin_configure_dt(&caps_led, GPIO_OUTPUT_INACTIVE);
    if (err) {
        LOG_ERR("Caps LED configure failed: %d", err);
        return err;
    }
#endif
#ifdef HAVE_VOL_LED
    if (gpio_is_ready_dt(&vol_mute_led)) {
        gpio_pin_configure_dt(&vol_mute_led, GPIO_OUTPUT_INACTIVE);
    }
#endif
#ifdef HAVE_MIC_LED
    if (gpio_is_ready_dt(&mic_mute_led)) {
        gpio_pin_configure_dt(&mic_mute_led, GPIO_OUTPUT_INACTIVE);
    }
#endif
#ifdef HAVE_POWER_LED
    k_work_init_delayable(&led_work, led_work_handler);
    led_pwm_init();
    power_led_update();
#endif
    return 0;
}

SYS_INIT(tp_kbd_led_init, APPLICATION, CONFIG_APPLICATION_INIT_PRIORITY);

static int tp_kbd_led_listener(const zmk_event_t *eh) {
    const struct zmk_hid_indicators_changed *ev = as_zmk_hid_indicators_changed(eh);
    if (!ev) {
        return ZMK_EV_EVENT_BUBBLE;
    }

    const bool caps = ev->indicators & IND_CAPS_LOCK;
    const bool num = ev->indicators & IND_NUM_LOCK;

    LOG_DBG("Host indicators: 0x%02x (caps %d, num %d, scroll %d)", ev->indicators, caps, num,
            !!(ev->indicators & IND_SCROLL_LOCK));

    caps_host = caps;
    caps_led_apply();

#if IS_ENABLED(CONFIG_TP_MUTE_LEDS) && IS_ENABLED(CONFIG_TP_MUTE_LEDS_FROM_HOST)
    vol_muted = ev->indicators & IND_MUTE;
    mic_muted = ev->indicators & IND_MIC_MUTE;
    mute_leds_apply();
#endif

    if (num) {
        LAYER_ON(CONFIG_TP_NUMLOCK_LAYER);
    } else {
        LAYER_OFF(CONFIG_TP_NUMLOCK_LAYER);
    }

    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(tp_kbd_led, tp_kbd_led_listener);
ZMK_SUBSCRIPTION(tp_kbd_led, zmk_hid_indicators_changed);

static int tp_usb_listener(const zmk_event_t *eh) {
    usb_suspended = zmk_usb_get_status() == USB_DC_SUSPEND;
    caps_led_apply();
    mute_leds_apply();
#ifdef HAVE_MATRIX
    matrix_apply(usb_suspended);
#endif
#if IS_ENABLED(CONFIG_TP_SUSPEND_TRACKPOINT_OFF)
    zmk_mouse_ps2_set_host_asleep(usb_suspended);
#endif
#ifdef HAVE_POWER_LED
    power_led_update();
#endif
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(tp_usb, tp_usb_listener);
ZMK_SUBSCRIPTION(tp_usb, zmk_usb_conn_state_changed);

/* Fn / Power pressed while the host sleeps: ask the host to wake up. Pressing Fn alone sends
 * no HID report (it is a layer key), so the wake-up request is issued here explicitly. */
static int tp_wake_listener(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);

    if (ev && ev->state && usb_suspended &&
        (ev->position == CONFIG_TP_WAKE_POSITION_POWER ||
         ev->position == CONFIG_TP_WAKE_POSITION_FN)) {
        int err = usb_wakeup_request();
        LOG_INF("Wake-up request (position %u): %d", ev->position, err);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(tp_wake, tp_wake_listener);
ZMK_SUBSCRIPTION(tp_wake, zmk_position_state_changed);

#if IS_ENABLED(CONFIG_TP_MUTE_LEDS) && !IS_ENABLED(CONFIG_TP_MUTE_LEDS_FROM_HOST)
/* Mute / Mic-mute keys: toggle the LED on every press. */
static int tp_mute_keys_listener(const zmk_event_t *eh) {
    const struct zmk_keycode_state_changed *ev = as_zmk_keycode_state_changed(eh);

    if (!ev || !ev->state) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    if (ev->usage_page == CONFIG_TP_VOL_MUTE_PAGE && ev->keycode == CONFIG_TP_VOL_MUTE_KEYCODE) {
        vol_muted = !vol_muted;
        mute_leds_apply();
    } else if (ev->usage_page == CONFIG_TP_MIC_MUTE_PAGE &&
               ev->keycode == CONFIG_TP_MIC_MUTE_KEYCODE) {
        mic_muted = !mic_muted;
        mute_leds_apply();
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(tp_mute_keys, tp_mute_keys_listener);
ZMK_SUBSCRIPTION(tp_mute_keys, zmk_keycode_state_changed);
#endif
