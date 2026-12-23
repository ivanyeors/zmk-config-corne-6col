/*
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

#include "bongo_cat.h"

#define IDLE_FRAME_MS 250
#define TYPING_TIMEOUT_MS 400

static const struct bongo_cat_frames *cat_frames;
static lv_obj_t *cat_img;
static uint32_t last_press_ms;
static uint8_t idle_frame;
static bool tap_a_next = true;

static void show_idle_frame(lv_timer_t *timer) {
    if (k_uptime_get_32() - last_press_ms < TYPING_TIMEOUT_MS) {
        return;
    }
    lv_img_set_src(cat_img, cat_frames->idle[idle_frame]);
    idle_frame = (idle_frame + 1) % BONGO_CAT_IDLE_FRAME_COUNT;
}

struct key_press_state {
    bool pressed;
};

static struct key_press_state key_press_from_event(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);
    return (struct key_press_state){.pressed = ev != NULL && ev->state};
}

static void tap_paw(struct key_press_state state) {
    if (!state.pressed || cat_img == NULL) {
        return;
    }
    last_press_ms = k_uptime_get_32();
    lv_img_set_src(cat_img, tap_a_next ? cat_frames->tap_a : cat_frames->tap_b);
    tap_a_next = !tap_a_next;
}

ZMK_DISPLAY_WIDGET_LISTENER(bongo_cat_listener, struct key_press_state, tap_paw,
                            key_press_from_event)
ZMK_SUBSCRIPTION(bongo_cat_listener, zmk_position_state_changed);

lv_obj_t *bongo_cat_create(lv_obj_t *parent, const struct bongo_cat_frames *frames) {
    cat_frames = frames;
    cat_img = lv_img_create(parent);
    lv_img_set_src(cat_img, frames->idle[0]);

    lv_timer_create(show_idle_frame, IDLE_FRAME_MS, NULL);
    bongo_cat_listener_init();

    return cat_img;
}
