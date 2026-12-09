// main/main.c -- FoloToy AI Passport apps: a home screen plus the
// currency converter (MYR / KRW to SGD).
//
// Controls
//   Home screen (shown at boot)
//     UP / DOWN           move through the app list
//     OK click            open the highlighted app
//   Converter screen
//     UP / DOWN press     change the amount by the current step
//     UP / DOWN hold      keep changing, faster the longer it is held
//     OK click            cycle the step: 1, 10, 100, 1000
//     OK hold             open the menu: Pair / rate, Home, Back
//   Menu
//     UP / DOWN           pick a row
//     OK click            select it (Home returns to the home screen)
//     OK hold             close the menu
//   Choose pair screen
//     UP / DOWN           pick MYR or KRW
//     OK click            go on to that pair's rate
//     OK hold             cancel, back to the converter
//   Set rate screen
//     UP / DOWN (hold)    adjust the rate by 0.0001 (holding speeds up 10x, 100x)
//     OK click            save to flash and show that pair on the converter
//     OK hold             cancel without saving
//
// Adding an app: implement its screens and state like fx_*, add a row to APPS[]
// and route input to it while it is the active app.
//
// Threading
//   Button callbacks run on the shared esp_timer task and only enqueue an event.
//   One app task owns the fx_app_t state, drains the queue, runs the hold-repeat
//   ticks and the battery refresh, and takes the LVGL lock around each redraw.
//   Saving to NVS happens on the fx_store worker task.
#include "bsp_i2c.h"
#include "bsp_display.h"
#include "bsp_button.h"
#include "bsp_battery.h"
#include "bsp_pins.h"
#include "fx_model.h"
#include "fx_store.h"
#include "fx_ui.h"
#include "home_nav.h"
#include "home_ui.h"
#include "key_guard.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

static const char *TAG = "fxconv";

#define INPUT_QUEUE_DEPTH    8
#define APP_TASK_STACK       4096
#define BATTERY_PERIOD_MS    30000
#define LVGL_LOCK_MS         500

typedef struct {
    bsp_btn_t btn;
    bsp_btn_ev_t event;
} input_event_t;

static QueueHandle_t s_input_queue;
static volatile bool s_input_ready;
static bool s_battery_ok;
static fx_app_t s_app;   // owned by app_task after startup

// Apps listed on the home screen, in order.
typedef enum {
    APP_CONVERTER = 0,
    APP_COUNT,
} app_id_t;
static const char *const APP_NAMES[APP_COUNT] = {
    [APP_CONVERTER] = "Currency",
};
static home_nav_t s_home;
static bool s_in_home = true;   // owned by app_task after startup

// See the long comment in key_guard.h: after a deep-sleep key wake the waking key
// is still held during boot; swallow its events until it is released.
#define KEY_GUARD_MAX_US (10LL * 1000 * 1000)
static key_guard_t s_key_guard;

static bool map_input(const input_event_t *in, fx_input_t *out) {
    switch (in->event) {
    case BSP_BTN_PRESS:
        if (in->btn == BSP_BTN_UP)   { *out = FX_IN_UP_PRESS;   return true; }
        if (in->btn == BSP_BTN_DOWN) { *out = FX_IN_DOWN_PRESS; return true; }
        return false;                 // OK acts on click / long, not on press
    case BSP_BTN_LONG:
        if (in->btn == BSP_BTN_UP)   { *out = FX_IN_UP_LONG;   return true; }
        if (in->btn == BSP_BTN_DOWN) { *out = FX_IN_DOWN_LONG; return true; }
        *out = FX_IN_OK_LONG;
        return true;
    case BSP_BTN_RELEASE:
        *out = FX_IN_RELEASE;
        return true;
    case BSP_BTN_CLICK:
        if (in->btn == BSP_BTN_OK) { *out = FX_IN_OK_CLICK; return true; }
        return false;                 // UP/DOWN already stepped on press
    case BSP_BTN_DOUBLE:
        if (in->btn == BSP_BTN_OK) { *out = FX_IN_OK_DOUBLE; return true; }
        return false;                 // each UP/DOWN tap already stepped on press
    }
    return false;
}

static void show_home(void) {
    s_in_home = true;
    if (!bsp_lvgl_lock(LVGL_LOCK_MS)) return;
    home_ui_render(s_home.selected, true);
    bsp_lvgl_unlock();
}

static void open_app(app_id_t app) {
    switch (app) {
    case APP_CONVERTER:
        s_in_home = false;
        fx_app_open(&s_app);
        if (!bsp_lvgl_lock(LVGL_LOCK_MS)) return;
        fx_ui_render(&s_app, true, fx_store_has_error());
        bsp_lvgl_unlock();
        break;
    case APP_COUNT:
        break;
    }
}

// Home screen input: UP/DOWN act on press so quick taps are never merged away;
// OK opens on click (or a merged double click).
static void home_input(const input_event_t *in) {
    if (in->event == BSP_BTN_PRESS && in->btn != BSP_BTN_OK) {
        if (home_nav_move(&s_home, in->btn == BSP_BTN_UP ? 1 : -1) &&
            bsp_lvgl_lock(LVGL_LOCK_MS)) {
            home_ui_render(s_home.selected, false);
            bsp_lvgl_unlock();
        }
    } else if (in->btn == BSP_BTN_OK &&
               (in->event == BSP_BTN_CLICK || in->event == BSP_BTN_DOUBLE)) {
        open_app((app_id_t)s_home.selected);
    }
}

static void apply(fx_input_t input) {
    const uint32_t fx = fx_app_handle(&s_app, input);
    if (fx & FX_EFFECT_SAVE) fx_store_request_save(&s_app);
    if (fx & FX_EFFECT_EXIT) {
        show_home();
        return;
    }
    if (!(fx & (FX_EFFECT_REDRAW | FX_EFFECT_SCREEN))) return;
    if (!bsp_lvgl_lock(LVGL_LOCK_MS)) return;
    fx_ui_render(&s_app, (fx & FX_EFFECT_SCREEN) != 0, fx_store_has_error());
    bsp_lvgl_unlock();
}

static void refresh_battery(void) {
    const int soc = s_battery_ok ? bsp_battery_soc() : -1;
    if (!bsp_lvgl_lock(LVGL_LOCK_MS)) return;
    fx_ui_set_battery(soc);
    home_ui_set_battery(soc);
    bsp_lvgl_unlock();
}

static void app_task(void *arg) {
    (void)arg;
    int64_t next_battery_us = esp_timer_get_time() + (int64_t)BATTERY_PERIOD_MS * 1000;
    bool last_store_error = fx_store_has_error();

    for (;;) {
        // Sleep until the next key event, hold-repeat tick or battery refresh.
        const int64_t now = esp_timer_get_time();
        int64_t wait_ms = (next_battery_us - now) / 1000;
        if (wait_ms < 0) wait_ms = 0;
        const uint32_t repeat_ms = s_in_home ? 0 : fx_app_repeat_delay_ms(&s_app);
        if (repeat_ms && repeat_ms < wait_ms) wait_ms = repeat_ms;

        input_event_t in;
        if (xQueueReceive(s_input_queue, &in, pdMS_TO_TICKS(wait_ms)) == pdTRUE) {
            fx_input_t input;
            if (s_in_home) {
                home_input(&in);
            } else if (map_input(&in, &input)) {
                apply(input);
            }
        } else if (!s_in_home && fx_app_repeat_delay_ms(&s_app)) {
            apply(FX_IN_REPEAT);
        }

        if (esp_timer_get_time() >= next_battery_us) {
            refresh_battery();
            next_battery_us = esp_timer_get_time() + (int64_t)BATTERY_PERIOD_MS * 1000;
        }

        // A save that fails in the background shows up on the converter.
        const bool store_error = fx_store_has_error();
        if (store_error != last_store_error && !s_in_home &&
            s_app.screen == FX_SCREEN_CONVERT &&
            bsp_lvgl_lock(LVGL_LOCK_MS)) {
            fx_ui_render(&s_app, false, store_error);
            bsp_lvgl_unlock();
        }
        last_store_error = store_error;
    }
}

// Runs on the shared esp_timer task: enqueue only, never block.
static void on_key(bsp_btn_t btn, bsp_btn_ev_t ev, void *user) {
    (void)user;
    // Consume the guard before the readiness check so an early release still disarms it.
    const bool was_armed = s_key_guard.armed;
    if (key_guard_consume(&s_key_guard, ev == BSP_BTN_RELEASE, esp_timer_get_time())) {
        if (was_armed && !s_key_guard.armed) {
            ESP_LOGI(TAG, "wake key released; buttons active");
        }
        return;
    }
    if (!s_input_ready || !s_input_queue) return;
    const input_event_t input = { .btn = btn, .event = ev };
    (void)xQueueSend(s_input_queue, &input, 0);
}

void app_main(void) {
    ESP_LOGI(TAG, "currency converter starting");
    const uint32_t wake_causes = esp_sleep_get_wakeup_causes();
    if (wake_causes & (1u << ESP_SLEEP_WAKEUP_GPIO)) {
        key_guard_arm(&s_key_guard, esp_timer_get_time(), KEY_GUARD_MAX_US);
    }

    bsp_i2c_init();
    if (bsp_display_init() != ESP_OK || !bsp_lvgl_init()) {
        ESP_LOGE(TAG, "display/LVGL init failed (MOSI=%d SCLK=%d CS=%d DC=%d BL=%d)",
                 BSP_LCD_MOSI, BSP_LCD_SCLK, BSP_LCD_CS, BSP_LCD_DC, BSP_LCD_BL);
        return;
    }
    bsp_display_backlight(100);

    // State and saved rates first, so the first frame already shows them.
    fx_app_init(&s_app);
    if (!fx_store_init(&s_app)) {
        ESP_LOGW(TAG, "storage unavailable; rates will not survive a reboot");
    }
    s_battery_ok = bsp_battery_init() == ESP_OK;

    if (!bsp_lvgl_lock(1000)) {
        ESP_LOGE(TAG, "could not take the LVGL lock to build the UI");
        return;
    }
    fx_ui_create();
    home_nav_init(&s_home, APP_COUNT);
    home_ui_create(APP_NAMES, APP_COUNT);
    home_ui_render(s_home.selected, true);   // boot into the home screen
    bsp_lvgl_unlock();
    refresh_battery();

    s_input_queue = xQueueCreate(INPUT_QUEUE_DEPTH, sizeof(input_event_t));
    if (!s_input_queue ||
        xTaskCreate(app_task, "fx_app", APP_TASK_STACK, NULL, 5, NULL) != pdPASS) {
        ESP_LOGE(TAG, "could not start the app task");
        return;
    }

    const esp_err_t button_err = bsp_button_init(on_key, NULL);
    if (button_err != ESP_OK) {
        ESP_LOGE(TAG, "button init failed: %s", esp_err_to_name(button_err));
        return;
    }
    if (s_key_guard.armed) {
        // If the wake key came up before the driver started, no release event will
        // arrive; sync with the real level once.
        key_guard_sync_released(&s_key_guard,
                                bsp_button_read_mv() >= BSP_BTN_MV_RELEASED_MIN);
    }
    s_input_ready = true;
    ESP_LOGI(TAG, "ready: pair=%s battery=%d store_error=%d",
             fx_pair_info(s_app.pair)->code, s_battery_ok, fx_store_has_error());
}
