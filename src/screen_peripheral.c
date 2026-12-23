/*
 * Right half: bongo cat lying sideways across the whole nice!view.
 *
 * SPDX-License-Identifier: MIT
 */

#include <lvgl.h>

#include "bongo_cat.h"

LV_IMG_DECLARE(bongo_sideways_tap_a);
LV_IMG_DECLARE(bongo_sideways_tap_b);
LV_IMG_DECLARE(bongo_sideways_idle_1);
LV_IMG_DECLARE(bongo_sideways_idle_2);
LV_IMG_DECLARE(bongo_sideways_idle_3);
LV_IMG_DECLARE(bongo_sideways_idle_4);
LV_IMG_DECLARE(bongo_sideways_idle_5);

static const struct bongo_cat_frames sideways_frames = {
    .tap_a = &bongo_sideways_tap_a,
    .tap_b = &bongo_sideways_tap_b,
    .idle = {&bongo_sideways_idle_1, &bongo_sideways_idle_2, &bongo_sideways_idle_3,
             &bongo_sideways_idle_4, &bongo_sideways_idle_5},
};

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, lv_color_black(), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    lv_obj_t *cat = bongo_cat_create(screen, &sideways_frames);
    lv_obj_align(cat, LV_ALIGN_CENTER, 0, 0);

    return screen;
}
