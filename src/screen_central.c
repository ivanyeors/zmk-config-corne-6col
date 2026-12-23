/*
 * Left half: keyboard stats on top, upright bongo cat at the bottom.
 *
 * The nice!view is mounted portrait (68 wide x 160 tall as you look at it) but the panel is
 * 160x68 landscape. Stats are drawn upright on 68x68 canvases, then rotated 90 degrees.
 * Viewer top = panel right; viewer bottom = panel left.
 *
 * SPDX-License-Identifier: MIT
 */

#include <stdio.h>
#include <string.h>

#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/battery.h>
#include <zmk/ble.h>
#include <zmk/display.h>
#include <zmk/endpoints.h>
#include <zmk/event_manager.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/ble_active_profile_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/keymap.h>
#include <zmk/wpm.h>

#include "bongo_cat.h"

LV_IMG_DECLARE(bongo_upright_tap_a);
LV_IMG_DECLARE(bongo_upright_tap_b);
LV_IMG_DECLARE(bongo_upright_idle_1);
LV_IMG_DECLARE(bongo_upright_idle_2);
LV_IMG_DECLARE(bongo_upright_idle_3);
LV_IMG_DECLARE(bongo_upright_idle_4);
LV_IMG_DECLARE(bongo_upright_idle_5);

static const struct bongo_cat_frames upright_frames = {
    .tap_a = &bongo_upright_tap_a,
    .tap_b = &bongo_upright_tap_b,
    .idle = {&bongo_upright_idle_1, &bongo_upright_idle_2, &bongo_upright_idle_3,
             &bongo_upright_idle_4, &bongo_upright_idle_5},
};

#define CANVAS_SIZE 68
#define WPM_SAMPLES 17
#define WPM_GRAPH_TOP 26
#define WPM_GRAPH_BOTTOM 56
#define WPM_GRAPH_MIN_SCALE 40
#define BATTERY_UNKNOWN 0xFF

#define BACKGROUND lv_color_black()
#define FOREGROUND lv_color_white()

struct status_state {
    bool usb_output;
    uint8_t ble_profile;
    bool ble_connected;
    uint8_t battery_left;
    uint8_t battery_right;
    const char *layer_name;
    uint8_t layer_index;
    uint8_t wpm;
    uint8_t wpm_history[WPM_SAMPLES];
};

static lv_obj_t *top_canvas;
static lv_obj_t *middle_canvas;
static lv_color_t top_buf[CANVAS_SIZE * CANVAS_SIZE];
static lv_color_t middle_buf[CANVAS_SIZE * CANVAS_SIZE];

static void rotate_to_panel(lv_obj_t *canvas, lv_color_t buf[]) {
    static lv_color_t upright_copy[CANVAS_SIZE * CANVAS_SIZE];
    memcpy(upright_copy, buf, sizeof(upright_copy));
    lv_img_dsc_t img = {
        .header.cf = LV_IMG_CF_TRUE_COLOR,
        .header.w = CANVAS_SIZE,
        .header.h = CANVAS_SIZE,
        .data = (const uint8_t *)upright_copy,
    };
    lv_canvas_fill_bg(canvas, BACKGROUND, LV_OPA_COVER);
    lv_canvas_transform(canvas, &img, 900, LV_IMG_ZOOM_NONE, -1, 0, CANVAS_SIZE / 2,
                        CANVAS_SIZE / 2, true);
}

static void draw_text(lv_obj_t *canvas, lv_coord_t x, lv_coord_t y, lv_coord_t width,
                      const lv_font_t *font, lv_text_align_t align, const char *text) {
    lv_draw_label_dsc_t dsc;
    lv_draw_label_dsc_init(&dsc);
    dsc.color = FOREGROUND;
    dsc.font = font;
    dsc.align = align;
    lv_canvas_draw_text(canvas, x, y, width, &dsc, text);
}

static void draw_divider(lv_obj_t *canvas, lv_coord_t y) {
    lv_draw_rect_dsc_t dsc;
    lv_draw_rect_dsc_init(&dsc);
    dsc.bg_color = FOREGROUND;
    lv_canvas_draw_rect(canvas, 0, y, CANVAS_SIZE, 1, &dsc);
}

static void format_battery(char *buf, size_t len, char side, uint8_t level) {
    if (level == BATTERY_UNKNOWN) {
        snprintf(buf, len, "%c   --", side);
    } else {
        snprintf(buf, len, "%c %3u%%", side, level);
    }
}

// Connection, both batteries, active layer.
static void draw_top(const struct status_state *state) {
    lv_canvas_fill_bg(top_canvas, BACKGROUND, LV_OPA_COVER);

    char output[16];
    if (state->usb_output) {
        snprintf(output, sizeof(output), LV_SYMBOL_USB " USB");
    } else {
        snprintf(output, sizeof(output), LV_SYMBOL_BLUETOOTH " %u", state->ble_profile + 1);
    }
    draw_text(top_canvas, 0, 0, CANVAS_SIZE, &lv_font_montserrat_14, LV_TEXT_ALIGN_LEFT, output);
    if (!state->usb_output) {
        draw_text(top_canvas, 0, 0, CANVAS_SIZE, &lv_font_montserrat_14, LV_TEXT_ALIGN_RIGHT,
                  state->ble_connected ? LV_SYMBOL_OK : LV_SYMBOL_CLOSE);
    }

    char battery[12];
    format_battery(battery, sizeof(battery), 'L', state->battery_left);
    draw_text(top_canvas, 0, 20, CANVAS_SIZE, &lv_font_unscii_8, LV_TEXT_ALIGN_LEFT, battery);
    format_battery(battery, sizeof(battery), 'R', state->battery_right);
    draw_text(top_canvas, 0, 30, CANVAS_SIZE, &lv_font_unscii_8, LV_TEXT_ALIGN_LEFT, battery);

    draw_divider(top_canvas, 42);

    char layer[12];
    if (state->layer_name != NULL && state->layer_name[0] != '\0') {
        snprintf(layer, sizeof(layer), "%s", state->layer_name);
    } else {
        snprintf(layer, sizeof(layer), "L%u", state->layer_index);
    }
    draw_text(top_canvas, 0, 47, CANVAS_SIZE, &lv_font_montserrat_18, LV_TEXT_ALIGN_CENTER, layer);

    rotate_to_panel(top_canvas, top_buf);
}

// Typing speed number and a graph of recent speeds.
static void draw_middle(const struct status_state *state) {
    lv_canvas_fill_bg(middle_canvas, BACKGROUND, LV_OPA_COVER);

    draw_divider(middle_canvas, 0);
    draw_text(middle_canvas, 0, 9, CANVAS_SIZE, &lv_font_unscii_8, LV_TEXT_ALIGN_LEFT, "WPM");
    char wpm[8];
    snprintf(wpm, sizeof(wpm), "%u", state->wpm);
    draw_text(middle_canvas, 0, 4, CANVAS_SIZE, &lv_font_montserrat_18, LV_TEXT_ALIGN_RIGHT, wpm);

    uint8_t scale = WPM_GRAPH_MIN_SCALE;
    for (int i = 0; i < WPM_SAMPLES; i++) {
        scale = MAX(scale, state->wpm_history[i]);
    }
    const int graph_height = WPM_GRAPH_BOTTOM - WPM_GRAPH_TOP;
    lv_point_t points[WPM_SAMPLES];
    for (int i = 0; i < WPM_SAMPLES; i++) {
        points[i].x = i * (CANVAS_SIZE - 1) / (WPM_SAMPLES - 1);
        points[i].y = WPM_GRAPH_BOTTOM - state->wpm_history[i] * graph_height / scale;
    }
    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = FOREGROUND;
    line.width = 1;
    lv_canvas_draw_line(middle_canvas, points, WPM_SAMPLES, &line);

    rotate_to_panel(middle_canvas, middle_buf);
}

static void redraw(struct status_state state) {
    if (top_canvas == NULL) {
        return;
    }
    draw_top(&state);
    draw_middle(&state);
}

static struct status_state read_status(const zmk_event_t *eh) {
    static uint8_t battery_right = BATTERY_UNKNOWN;
    static uint8_t wpm_history[WPM_SAMPLES];

    const struct zmk_peripheral_battery_state_changed *peripheral_battery =
        as_zmk_peripheral_battery_state_changed(eh);
    if (peripheral_battery != NULL) {
        battery_right = peripheral_battery->state_of_charge;
    }

    const struct zmk_wpm_state_changed *wpm_event = as_zmk_wpm_state_changed(eh);
    if (wpm_event != NULL) {
        memmove(wpm_history, wpm_history + 1, WPM_SAMPLES - 1);
        wpm_history[WPM_SAMPLES - 1] = MIN(wpm_event->state, UINT8_MAX);
    }

    struct zmk_endpoint_instance endpoint = zmk_endpoints_selected();
    zmk_keymap_layer_index_t layer = zmk_keymap_highest_layer_active();

    struct status_state state = {
        .usb_output = endpoint.transport == ZMK_TRANSPORT_USB,
        .ble_profile = zmk_ble_active_profile_index(),
        .ble_connected = zmk_ble_active_profile_is_connected(),
        .battery_left = zmk_battery_state_of_charge(),
        .battery_right = battery_right,
        .layer_index = layer,
        .layer_name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(layer)),
        .wpm = MIN(zmk_wpm_get_state(), UINT8_MAX),
    };
    memcpy(state.wpm_history, wpm_history, sizeof(wpm_history));
    return state;
}

ZMK_DISPLAY_WIDGET_LISTENER(status_listener, struct status_state, redraw, read_status)
ZMK_SUBSCRIPTION(status_listener, zmk_battery_state_changed);
ZMK_SUBSCRIPTION(status_listener, zmk_peripheral_battery_state_changed);
ZMK_SUBSCRIPTION(status_listener, zmk_endpoint_changed);
ZMK_SUBSCRIPTION(status_listener, zmk_ble_active_profile_changed);
ZMK_SUBSCRIPTION(status_listener, zmk_layer_state_changed);
ZMK_SUBSCRIPTION(status_listener, zmk_wpm_state_changed);

lv_obj_t *zmk_display_status_screen() {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_bg_color(screen, BACKGROUND, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(screen, LV_OPA_COVER, LV_PART_MAIN);

    top_canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(top_canvas, top_buf, CANVAS_SIZE, CANVAS_SIZE, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(top_canvas, LV_ALIGN_TOP_RIGHT, 0, 0);

    middle_canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(middle_canvas, middle_buf, CANVAS_SIZE, CANVAS_SIZE,
                         LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(middle_canvas, LV_ALIGN_TOP_RIGHT, -CANVAS_SIZE, 0);

    lv_obj_t *cat = bongo_cat_create(screen, &upright_frames);
    lv_obj_align(cat, LV_ALIGN_LEFT_MID, 0, 0);

    status_listener_init();

    return screen;
}
