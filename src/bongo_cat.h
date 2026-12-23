#pragma once

#include <lvgl.h>

#define BONGO_CAT_IDLE_FRAME_COUNT 5

struct bongo_cat_frames {
    const lv_img_dsc_t *tap_a;
    const lv_img_dsc_t *tap_b;
    const lv_img_dsc_t *idle[BONGO_CAT_IDLE_FRAME_COUNT];
};

// Creates the cat image; it taps on every key press and idles once typing stops.
lv_obj_t *bongo_cat_create(lv_obj_t *parent, const struct bongo_cat_frames *frames);
