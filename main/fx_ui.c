// main/fx_ui.c -- see fx_ui.h.
//
// Layout notes (240 x 320 portrait, corners masked to a 30 px radius):
// everything is centred horizontally; the only corner element is the battery
// label, kept 34 px in from the right and 12 px down so it clears the mask.
// Only built-in Montserrat fonts and ASCII text are used (no CJK glyphs needed).
#include "fx_ui.h"

#include <stdio.h>
#include <string.h>

#include "lvgl.h"
#include "ui_theme.h"


// Converter
static lv_obj_t *s_conv_scr;
static lv_obj_t *s_battery;
static lv_obj_t *s_pair_title;
static lv_obj_t *s_code;
static lv_obj_t *s_amount;
static lv_obj_t *s_sgd;
static lv_obj_t *s_step;
static lv_obj_t *s_rate;
static lv_obj_t *s_hint;

// Pair picker
static lv_obj_t *s_pick_scr;
static lv_obj_t *s_pick_row[FX_PAIR_COUNT];
static lv_obj_t *s_pick_label[FX_PAIR_COUNT];

// Hold-OK menu
static lv_obj_t *s_menu_scr;
static lv_obj_t *s_menu_row[FX_MENU_COUNT];
static lv_obj_t *s_menu_label[FX_MENU_COUNT];

// Rate editor
static lv_obj_t *s_edit_scr;
static lv_obj_t *s_edit_unit;
static lv_obj_t *s_edit_value;

static lv_obj_t *screen_new(void) {
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_color(scr, lv_color_hex(COLOR_BG), 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    return scr;
}

static lv_obj_t *label_new(lv_obj_t *parent, const lv_font_t *font, uint32_t color, int y) {
    lv_obj_t *l = lv_label_create(parent);
    lv_obj_set_style_text_font(l, font, 0);
    lv_obj_set_style_text_color(l, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
    lv_label_set_text(l, "");
    lv_obj_align(l, LV_ALIGN_TOP_MID, 0, y);
    return l;
}

static void pair_title_text(fx_pair_t pair, char *buf, size_t size) {
    snprintf(buf, size, "%s  " LV_SYMBOL_RIGHT "  SGD", fx_pair_info(pair)->code);
}

static void build_converter(void) {
    s_conv_scr = screen_new();
    s_battery = lv_label_create(s_conv_scr);
    lv_obj_set_style_text_font(s_battery, &lv_font_montserrat_14, 0);
    lv_obj_set_style_text_color(s_battery, lv_color_hex(COLOR_MUTED), 0);
    lv_label_set_text(s_battery, "");
    lv_obj_align(s_battery, LV_ALIGN_TOP_RIGHT, -34, 12);

    s_pair_title = label_new(s_conv_scr, &lv_font_montserrat_20, COLOR_ACCENT, 40);
    s_code       = label_new(s_conv_scr, &lv_font_montserrat_14, COLOR_MUTED, 92);
    s_amount     = label_new(s_conv_scr, &lv_font_montserrat_40, COLOR_TEXT, 112);
    s_sgd        = label_new(s_conv_scr, &lv_font_montserrat_28, COLOR_SGD, 180);
    s_step       = label_new(s_conv_scr, &lv_font_montserrat_14, COLOR_ACCENT, 236);
    s_rate       = label_new(s_conv_scr, &lv_font_montserrat_14, COLOR_MUTED, 266);
    s_hint       = label_new(s_conv_scr, &lv_font_montserrat_14, COLOR_MUTED, 288);
}

static void build_picker(void) {
    s_pick_scr = screen_new();
    lv_obj_t *title = label_new(s_pick_scr, &lv_font_montserrat_20, COLOR_TEXT, 40);
    lv_label_set_text(title, "Choose pair");

    for (int i = 0; i < FX_PAIR_COUNT; i++) {
        lv_obj_t *row = lv_obj_create(s_pick_scr);
        lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_size(row, 180, 56);
        lv_obj_align(row, LV_ALIGN_TOP_MID, 0, 96 + i * 70);
        lv_obj_set_style_radius(row, 12, 0);
        lv_obj_set_style_border_width(row, 0, 0);
        lv_obj_set_style_pad_all(row, 0, 0);
        s_pick_row[i] = row;

        lv_obj_t *l = lv_label_create(row);
        lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
        char buf[32];
        pair_title_text((fx_pair_t)i, buf, sizeof(buf));
        lv_label_set_text(l, buf);
        lv_obj_center(l);
        s_pick_label[i] = l;
    }

    lv_obj_t *h1 = label_new(s_pick_scr, &lv_font_montserrat_14, COLOR_MUTED, 250);
    lv_label_set_text(h1, "UP / DOWN: choose");
    lv_obj_t *h2 = label_new(s_pick_scr, &lv_font_montserrat_14, COLOR_MUTED, 272);
    lv_label_set_text(h2, "OK: next   Hold OK: cancel");
}

static lv_obj_t *row_new(lv_obj_t *parent, int y, int h, const char *text, lv_obj_t **label) {
    lv_obj_t *row = lv_obj_create(parent);
    lv_obj_remove_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_size(row, 180, h);
    lv_obj_align(row, LV_ALIGN_TOP_MID, 0, y);
    lv_obj_set_style_radius(row, 12, 0);
    lv_obj_set_style_border_width(row, 0, 0);
    lv_obj_set_style_pad_all(row, 0, 0);
    lv_obj_t *l = lv_label_create(row);
    lv_obj_set_style_text_font(l, &lv_font_montserrat_20, 0);
    lv_label_set_text(l, text);
    lv_obj_center(l);
    *label = l;
    return row;
}

static void build_menu(void) {
    static const char *const ROWS[FX_MENU_COUNT] = {
        [FX_MENU_SETTINGS] = "Pair / rate",
        [FX_MENU_HOME]     = LV_SYMBOL_HOME "  Home",
        [FX_MENU_BACK]     = "Back",
    };
    s_menu_scr = screen_new();
    lv_obj_t *title = label_new(s_menu_scr, &lv_font_montserrat_20, COLOR_TEXT, 40);
    lv_label_set_text(title, "Menu");
    for (int i = 0; i < FX_MENU_COUNT; i++) {
        s_menu_row[i] = row_new(s_menu_scr, 84 + i * 56, 46, ROWS[i], &s_menu_label[i]);
    }
    lv_obj_t *h1 = label_new(s_menu_scr, &lv_font_montserrat_14, COLOR_MUTED, 260);
    lv_label_set_text(h1, "UP / DOWN: choose");
    lv_obj_t *h2 = label_new(s_menu_scr, &lv_font_montserrat_14, COLOR_MUTED, 280);
    lv_label_set_text(h2, "OK: select   Hold OK: back");
}

static void build_editor(void) {
    s_edit_scr = screen_new();
    lv_obj_t *title = label_new(s_edit_scr, &lv_font_montserrat_20, COLOR_TEXT, 40);
    lv_label_set_text(title, "Set rate");
    s_edit_unit  = label_new(s_edit_scr, &lv_font_montserrat_20, COLOR_MUTED, 92);
    s_edit_value = label_new(s_edit_scr, &lv_font_montserrat_40, COLOR_ACCENT, 122);
    lv_obj_t *sgd = label_new(s_edit_scr, &lv_font_montserrat_20, COLOR_MUTED, 178);
    lv_label_set_text(sgd, "SGD");

    lv_obj_t *h1 = label_new(s_edit_scr, &lv_font_montserrat_14, COLOR_MUTED, 236);
    lv_label_set_text(h1, "UP / DOWN: adjust");
    lv_obj_t *h2 = label_new(s_edit_scr, &lv_font_montserrat_14, COLOR_MUTED, 256);
    lv_label_set_text(h2, "Hold to go faster");
    lv_obj_t *h3 = label_new(s_edit_scr, &lv_font_montserrat_14, COLOR_MUTED, 276);
    lv_label_set_text(h3, "OK: save   Hold OK: cancel");
}

void fx_ui_create(void) {
    build_converter();
    build_picker();
    build_menu();
    build_editor();
}

static void unit_text(fx_pair_t pair, char *buf, size_t size) {
    const fx_pair_info_t *info = fx_pair_info(pair);
    char unit[16];
    fx_format_grouped(info->unit, unit, sizeof(unit));
    snprintf(buf, size, "%s %s =", unit, info->code);
}

static void render_converter(const fx_app_t *app, bool store_error) {
    const fx_pair_info_t *info = fx_pair_info(app->pair);
    const uint32_t amount = app->amount[app->pair];
    const uint32_t rate = app->rate[app->pair];
    char buf[64];
    char num[32];

    pair_title_text(app->pair, buf, sizeof(buf));
    lv_label_set_text(s_pair_title, buf);
    lv_label_set_text(s_code, info->code);

    fx_format_grouped(amount, num, sizeof(num));
    // "9,999,999" is the widest value and still fits at 40 px.
    lv_label_set_text(s_amount, num);

    fx_format_cents(fx_sgd_cents(amount, rate, info->unit), num, sizeof(num));
    snprintf(buf, sizeof(buf), "S$ %s", num);
    // Very large results switch to the smaller font instead of running off-screen.
    lv_obj_set_style_text_font(s_sgd,
        strlen(buf) > 13 ? &lv_font_montserrat_20 : &lv_font_montserrat_28, 0);
    lv_label_set_text(s_sgd, buf);

    fx_format_grouped(fx_step_value(app->step_idx[app->pair]), num, sizeof(num));
    snprintf(buf, sizeof(buf), "Step %s   (OK)", num);
    lv_label_set_text(s_step, buf);

    char unit[24];
    unit_text(app->pair, unit, sizeof(unit));
    fx_format_rate(rate, num, sizeof(num));
    snprintf(buf, sizeof(buf), "%s %s SGD", unit, num);
    lv_label_set_text(s_rate, buf);

    // The hint line doubles as the storage warning so the rate line never overflows.
    lv_label_set_text(s_hint, store_error ? "Rate NOT saved to flash" : "Hold OK: menu");
    lv_obj_set_style_text_color(s_hint,
        lv_color_hex(store_error ? COLOR_WARN : COLOR_MUTED), 0);
}

static void render_picker(const fx_app_t *app) {
    for (int i = 0; i < FX_PAIR_COUNT; i++) {
        const bool sel = app->edit_pair == (fx_pair_t)i;
        lv_obj_set_style_bg_color(s_pick_row[i],
            lv_color_hex(sel ? COLOR_ACCENT : COLOR_PANEL), 0);
        lv_obj_set_style_text_color(s_pick_label[i],
            lv_color_hex(sel ? COLOR_BG : COLOR_TEXT), 0);
    }
}

static void render_menu(const fx_app_t *app) {
    for (int i = 0; i < FX_MENU_COUNT; i++) {
        const bool sel = app->menu_row == i;
        lv_obj_set_style_bg_color(s_menu_row[i], lv_color_hex(sel ? COLOR_ACCENT : COLOR_PANEL), 0);
        lv_obj_set_style_text_color(s_menu_label[i], lv_color_hex(sel ? COLOR_BG : COLOR_TEXT), 0);
    }
}

static void render_editor(const fx_app_t *app) {
    char buf[24];
    unit_text(app->edit_pair, buf, sizeof(buf));
    lv_label_set_text(s_edit_unit, buf);
    fx_format_rate(app->edit_rate, buf, sizeof(buf));
    lv_label_set_text(s_edit_value, buf);
}

void fx_ui_render(const fx_app_t *app, bool load_screen, bool store_error) {
    lv_obj_t *scr = s_conv_scr;
    switch (app->screen) {
    case FX_SCREEN_CONVERT:   render_converter(app, store_error); scr = s_conv_scr; break;
    case FX_SCREEN_PICK_PAIR: render_picker(app);                 scr = s_pick_scr; break;
    case FX_SCREEN_EDIT_RATE: render_editor(app);                 scr = s_edit_scr; break;
    case FX_SCREEN_MENU:      render_menu(app);                   scr = s_menu_scr; break;
    }
    if (load_screen) lv_screen_load(scr);
}

void fx_ui_set_battery(int soc) {
    if (!s_battery) return;
    if (soc < 0) {
        lv_label_set_text(s_battery, "");
        return;
    }
    lv_label_set_text_fmt(s_battery, "%d%%", soc);
}
