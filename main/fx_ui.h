// main/fx_ui.h -- The converter's own LVGL screens (converter, pair picker, rate editor).
//
// All three screens are built once at boot and switched with lv_screen_load(), never
// deleted, so no timer or task can outlive a screen it touches. Every function here
// must be called with bsp_lvgl_lock() held.
#pragma once

#include <stdbool.h>

#include "fx_model.h"

void fx_ui_create(void);

// Redraw the values of the screen in app->screen. When load_screen is true, also
// make that screen the visible one.
void fx_ui_render(const fx_app_t *app, bool load_screen, bool store_error);

// Battery percentage in the converter's top-right corner; soc < 0 hides it.
void fx_ui_set_battery(int soc);
