// main/home_ui.h -- The home screen: a list of this firmware's apps.
//
// Built once at boot and never deleted. Call every function with bsp_lvgl_lock() held.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define HOME_UI_MAX_APPS 4   // rows that fit between the title and the hint line

// names: app titles shown as rows (count <= HOME_UI_MAX_APPS).
void home_ui_create(const char *const *names, uint8_t count);

// Highlight `selected`; when load_screen is true also make Home the visible screen.
void home_ui_render(uint8_t selected, bool load_screen);

// Battery percentage in the top-right corner; soc < 0 hides it.
void home_ui_set_battery(int soc);
