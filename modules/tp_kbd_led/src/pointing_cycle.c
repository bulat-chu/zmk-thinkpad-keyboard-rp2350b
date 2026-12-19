/*
 * ThinkPad Fn+F8: step through the pointing devices, as on the original keyboards.
 *
 *   both on -> touchpad off -> TrackPoint off, touchpad on -> both off -> both on ...
 *
 * The step is taken from the devices' current state, so a separate TrackPoint toggle key or the
 * touchpad behavior do not confuse it. Without a touchpad in the build (node with
 * compatible "zmk,input-touchpad-synaptics-ps2") it only switches the TrackPoint on and off.
 * While the host sleeps both drivers switch their device off by themselves; that does not change
 * what is chosen here.
 */

#define DT_DRV_COMPAT zmk_behavior_pointing_cycle

#include <zephyr/device.h>
#include <zephyr/devicetree.h>
#include <zephyr/logging/log.h>
#include <drivers/behavior.h>

#include <zmk/behavior.h>
#include <zmk/input_mouse_ps2.h>

#define HAVE_TOUCHPAD DT_HAS_COMPAT_STATUS_OKAY(zmk_input_touchpad_synaptics_ps2)
#if HAVE_TOUCHPAD
#include <zmk/touchpad_power.h>
#endif

LOG_MODULE_DECLARE(zmk, CONFIG_ZMK_LOG_LEVEL);

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

static int on_keymap_binding_pressed(struct zmk_behavior_binding *binding,
                                     struct zmk_behavior_binding_event event) {
    const bool tp = zmk_mouse_ps2_is_enabled();
#if HAVE_TOUCHPAD
    const bool pad = zmk_touchpad_is_enabled();
    bool tp_next, pad_next;

    if (tp && pad) { /* 1: TrackPoint only */
        tp_next = true;
        pad_next = false;
    } else if (tp) { /* 2: touchpad only */
        tp_next = false;
        pad_next = true;
    } else if (pad) { /* 3: both off */
        tp_next = false;
        pad_next = false;
    } else { /* 4: both on */
        tp_next = true;
        pad_next = true;
    }
    LOG_INF("Pointing: TrackPoint %s, touchpad %s", tp_next ? "on" : "off", pad_next ? "on" : "off");
    zmk_touchpad_set_enabled(pad_next);
    zmk_mouse_ps2_set_enabled(tp_next);
#else
    LOG_INF("Pointing: TrackPoint %s", tp ? "off" : "on");
    zmk_mouse_ps2_set_enabled(!tp);
#endif
    return ZMK_BEHAVIOR_OPAQUE;
}

static int on_keymap_binding_released(struct zmk_behavior_binding *binding,
                                      struct zmk_behavior_binding_event event) {
    return ZMK_BEHAVIOR_OPAQUE;
}

static const struct behavior_driver_api behavior_pointing_cycle_driver_api = {
    .binding_pressed = on_keymap_binding_pressed,
    .binding_released = on_keymap_binding_released,
};

BEHAVIOR_DT_INST_DEFINE(0, NULL, NULL, NULL, NULL, POST_KERNEL,
                        CONFIG_KERNEL_INIT_PRIORITY_DEFAULT, &behavior_pointing_cycle_driver_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
