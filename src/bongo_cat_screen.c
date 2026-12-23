/*
 * Full-screen bongo cat for nice!view: taps a paw on every key press, idles when typing stops.
 *
 * SPDX-License-Identifier: MIT
 */

#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/events/position_state_changed.h>

LV_IMG_DECLARE(bongo_tap_a);
LV_IMG_DECLARE(bongo_tap_b);
LV_IMG_DECLARE(bongo_idle_1);
LV_IMG_DECLARE(bongo_idle_2);
LV_IMG_DECLARE(bongo_idle_3);
LV_IMG_DECLARE(bongo_idle_4);
LV_IMG_DECLARE(bongo_idle_5);

static const lv_img_dsc_t *const idle_frames[] = {
    &bongo_idle_1, &bongo_idle_2, &bongo_idle_3, &bongo_idle_4, &bongo_idle_5,
};

#define IDLE_FRAME_COUNT ARRAY_SIZE(idle_frames)
#define IDLE_FRAME_MS 250
#define TYPING_TIMEOUT_MS 400

static lv_obj_t *cat_img;
static uint32_t last_press_ms;
static uint8_t idle_frame;
static bool paw_a_next = true;

static void show_idle_frame(lv_timer_t *timer) {
    if (k_uptime_get_32() - last_press_ms < TYPING_TIMEOUT_MS) {
        return;
    }
    lv_img_set_src(cat_img, idle_frames[idle_frame]);
    idle_frame = (idle_frame + 1) % IDLE_FRAME_COUNT;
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
    lv_img_set_src(cat_img, paw_a_next ? &bongo_tap_a : &bongo_tap_b);
    paw_a_next = !paw_a_next;
}

ZMK_DISPLAY_WIDGET_LISTENER(bongo_cat_listener, struct key_press_state, tap_paw,
                            key_press_from_event)
ZMK_SUBSCRIPTION(bongo_cat_listener, zmk_position_state_changed);

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    cat_img = lv_img_create(screen);
    lv_img_set_src(cat_img, idle_frames[0]);
    lv_obj_align(cat_img, LV_ALIGN_CENTER, 0, 0);

    lv_timer_create(show_idle_frame, IDLE_FRAME_MS, NULL);
    bongo_cat_listener_init();

    return screen;
}
