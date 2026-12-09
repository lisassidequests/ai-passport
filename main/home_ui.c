// main/home_ui.c -- see home_ui.h.
//
// Layout (240 x 320, corners masked to 30 px): title at the top, up to four
// app rows 200 px wide in the middle, a hint line at the bottom, and the battery
// label 34 px in from the right edge so it clears the rounded corner.
#include "home_ui.h"

#include "lvgl.h"
#include "ui_theme.h"

static lv_obj_t *s_scr;
static lv_obj_t *s_battery;
static lv_obj_t *s_row[HOME_UI_MAX_APPS];
static lv_obj_t *s_row_label[HOME_UI_MAX_APPS];
static uint8_t s_count;

void home_ui_create(const char *const *names, uint8_t count) {
    if (count > HOME_UI_MAX_APPS) count = HOME_UI_MAX_APPS;
    s_count = count;

    s_scr = lv_obj_create(NULL);
    lv_obj_remove_flag(s_scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(s_scr, lv_color_hex(COLOR_BG), 0);
    lv_obj_set_style_bg_opa(s_scr, LV_OPA_COVER, 0);

    s_battery = lv_label_create(s_scr);
    lv_obj_set_style_text_font(s_battery, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_battery, lv_color_hex(COLOR_MUTED), 0);
    lv_label_set_text(s_battery, "");
    lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -34, 12);

    lv_obj_t *title = lv_label_create(s_scr);
    lv_obj_set_style_text_font(title, &lv_font_montserrat_20, 0);
    lv_obj_set_style_text_color(title, lv_color_hex(COLOR_TEXT), 0);
    lv_label_set_text(title, "My apps");
    lv_obj_align(title, LV_ALIGN_TOP_MID, 0, 40);

    for (uint8_t i = 0; i < count; i++) {
        lv_obj_t *row = lv_obj_create(s_scr);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(row, 200, 44);
        lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 84 + i * 52);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        s_row[i] = row;

        lv_obj_t *l = lv_label_create(row);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
        lv_label_set_text(l, names[i]);
        lv_obj_center(l);
        s_row_label[i] = l;
    }

    lv_obj_t *hint = lv_label_create(s_scr);
    lv_obj_set_style_text_font(hint, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(hint, lv_color_hex(COLOR_MUTED), 0);
    lv_label_set_text(hint, "UP / DOWN: choose   OK: open");
    lv_obj_align(hint, LV_ALIGN_TOP_MID, 0, 286);
}

void home_ui_render(uint8_t selected, bool load_screen) {
    for (uint8_t i = 0; i < s_count; i++) {
        const bool sel = i == selected;
        lv_obj_set_style_bg_color(s_row[i], lv_color_hex(sel ? COLOR_ACCENT : COLOR_PANEL), 0);
        lv_obj_set_style_text_color(s_row_label[i], lv_color_hex(sel ? COLOR_BG : COLOR_TEXT), 0);
    }
    if (load_screen) lv_screen_load(s_scr);
}

void home_ui_set_battery(int soc) {
    if (!s_battery) return;
    if (soc < 0) {
        lv_label_set_text(s_battery, "");
        return;
    }
    lv_label_set_text_fmt(s_battery, "%d%%", soc);
}
