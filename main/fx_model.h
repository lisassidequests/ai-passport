// main/fx_model.h -- Currency converter state machine and number formatting.
//
// Pure C with no ESP-IDF or LVGL dependency, so every rule here is covered by the
// host test tests/test_fx_model.c. main.c feeds button events in, then redraws or
// saves according to the returned effect flags.
//
// Money is kept in integers to avoid float rounding surprises:
//   amount      whole units of the foreign currency (1 MYR, 1 KRW)
//   rate_ticks  SGD for `unit` foreign units, in 1/10000 SGD
//               MYR: unit 1    -> 3130 means 1 MYR = 0.3130 SGD
//               KRW: unit 1000 -> 9671 means 1000 KRW = 0.9671 SGD
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    FX_PAIR_MYR = 0,
    FX_PAIR_KRW,
    FX_PAIR_COUNT,
} fx_pair_t;

typedef enum {
    FX_SCREEN_CONVERT = 0,   // main converter
    FX_SCREEN_PICK_PAIR,     // settings step 1: choose MYR or KRW
    FX_SCREEN_EDIT_RATE,     // settings step 2: adjust that pair's rate
    FX_SCREEN_MENU,          // hold-OK menu: change pair/rate, home, back
} fx_screen_t;

typedef enum {
    FX_MENU_SETTINGS = 0,    // "Change pair / rate"
    FX_MENU_HOME,            // leave the converter for the launcher
    FX_MENU_BACK,            // close the menu
    FX_MENU_COUNT,
} fx_menu_row_t;

typedef enum {
    FX_IN_UP_PRESS = 0,      // key went down: one step right away
    FX_IN_DOWN_PRESS,
    FX_IN_UP_LONG,           // held past the long-press threshold: start repeating
    FX_IN_DOWN_LONG,
    FX_IN_RELEASE,           // any key came up: stop repeating (never a command)
    FX_IN_OK_CLICK,
    FX_IN_OK_DOUBLE,         // two quick OK taps arrive merged as one event
    FX_IN_OK_LONG,
    FX_IN_REPEAT,            // hold-repeat tick from the app task
} fx_input_t;

// Effect flags returned by fx_app_handle().
#define FX_EFFECT_NONE    0u
#define FX_EFFECT_REDRAW  (1u << 0)  // redraw the current screen's values
#define FX_EFFECT_SCREEN  (1u << 1)  // the visible screen changed: load and redraw it
#define FX_EFFECT_SAVE    (1u << 2)  // persist rates and the selected pair
#define FX_EFFECT_EXIT    (1u << 3)  // leave the converter and show the home screen

#define FX_AMOUNT_MAX      9999999u
#define FX_RATE_TICKS_MIN  1u
#define FX_RATE_TICKS_MAX  999999u   // 99.9999 SGD per unit
#define FX_STEP_COUNT      4

typedef struct {
    const char *code;        // "MYR"
    uint32_t unit;           // foreign units the rate is quoted for (1 or 1000)
    uint32_t default_rate;   // rate_ticks placeholder until the user sets the real one
    uint32_t default_amount;
    uint8_t default_step;    // index into the step table
} fx_pair_info_t;

typedef struct {
    fx_screen_t screen;
    fx_pair_t pair;                          // pair shown on the converter
    uint32_t amount[FX_PAIR_COUNT];
    uint8_t step_idx[FX_PAIR_COUNT];
    uint32_t rate[FX_PAIR_COUNT];            // saved rates
    fx_pair_t edit_pair;                     // pair being chosen / edited in settings
    uint32_t edit_rate;                      // unsaved rate while editing
    uint8_t menu_row;                        // highlighted row on the hold-OK menu
    int8_t hold_dir;                         // +1 UP held, -1 DOWN held, 0 none
    uint32_t hold_count;                     // repeats since the hold started
} fx_app_t;

const fx_pair_info_t *fx_pair_info(fx_pair_t pair);
uint32_t fx_step_value(uint8_t step_idx);

// Called by the launcher when the converter is opened: start on the converter
// screen with no key held. Amounts, steps and rates are kept.
void fx_app_open(fx_app_t *app);

// Defaults: MYR pair, placeholder rates, per-pair default amount and step.
void fx_app_init(fx_app_t *app);
// Apply rates and pair restored from storage; out-of-range values keep defaults.
void fx_app_restore(fx_app_t *app, const uint32_t rate[FX_PAIR_COUNT], uint8_t pair);

uint32_t fx_app_handle(fx_app_t *app, fx_input_t input);

// Milliseconds until the next hold-repeat tick, or 0 when no key is held.
uint32_t fx_app_repeat_delay_ms(const fx_app_t *app);

// Repeat schedule: the interval shrinks and the rate multiplier grows the longer a
// key is held. Exposed for the host test.
uint32_t fx_repeat_interval_ms(uint32_t hold_count);
uint32_t fx_rate_repeat_multiplier(uint32_t hold_count);

// SGD cents for `amount` foreign units, rounded half up.
uint64_t fx_sgd_cents(uint32_t amount, uint32_t rate_ticks, uint32_t unit);

// Formatting helpers. All write a NUL-terminated string and return buf.
char *fx_format_grouped(uint64_t value, char *buf, size_t size);       // 25,000
char *fx_format_cents(uint64_t cents, char *buf, size_t size);         // 1,234.56
char *fx_format_rate(uint32_t rate_ticks, char *buf, size_t size);     // 0.3130
