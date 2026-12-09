// main/fx_model.c -- see fx_model.h. Pure logic, covered by tests/test_fx_model.c.
#include "fx_model.h"

#include <stdio.h>
#include <string.h>

// Placeholder rates from a web lookup on 9 Dec 2026 (sources disagreed slightly):
//   1 MYR  ~ 0.311 SGD                         (currencyrate.today, 7 Dec 2026)
//   1 SGD  ~ 1021 KRW  ->  1000 KRW ~ 0.9793 SGD  (XE mid-market, 8 Dec 2026)
// Mid-market, not a bank or money-changer rate. Set the real rate on the device.
static const fx_pair_info_t PAIRS[FX_PAIR_COUNT] = {
    [FX_PAIR_MYR] = { .code = "MYR", .unit = 1,    .default_rate = 3110,
                      .default_amount = 100,   .default_step = 0 },
    [FX_PAIR_KRW] = { .code = "KRW", .unit = 1000, .default_rate = 9793,
                      .default_amount = 10000, .default_step = 3 },
};

static const uint32_t STEPS[FX_STEP_COUNT] = { 1, 10, 100, 1000 };

const fx_pair_info_t *fx_pair_info(fx_pair_t pair) {
    if ((unsigned)pair >= FX_PAIR_COUNT) pair = FX_PAIR_MYR;
    return &PAIRS[pair];
}

uint32_t fx_step_value(uint8_t step_idx) {
    return STEPS[step_idx < FX_STEP_COUNT ? step_idx : 0];
}

void fx_app_init(fx_app_t *app) {
    memset(app, 0, sizeof(*app));
    app->screen = FX_SCREEN_CONVERT;
    app->pair = FX_PAIR_MYR;
    for (int i = 0; i < FX_PAIR_COUNT; i++) {
        app->amount[i] = PAIRS[i].default_amount;
        app->step_idx[i] = PAIRS[i].default_step;
        app->rate[i] = PAIRS[i].default_rate;
    }
}

void fx_app_open(fx_app_t *app) {
    app->screen = FX_SCREEN_CONVERT;
    app->hold_dir = 0;
    app->hold_count = 0;
}

static bool rate_valid(uint32_t r) {
    return r >= FX_RATE_TICKS_MIN && r <= FX_RATE_TICKS_MAX;
}

void fx_app_restore(fx_app_t *app, const uint32_t rate[FX_PAIR_COUNT], uint8_t pair) {
    for (int i = 0; i < FX_PAIR_COUNT; i++) {
        if (rate_valid(rate[i])) app->rate[i] = rate[i];
    }
    if (pair < FX_PAIR_COUNT) app->pair = (fx_pair_t)pair;
}

uint32_t fx_repeat_interval_ms(uint32_t hold_count) {
    if (hold_count < 8) return 150;
    if (hold_count < 24) return 80;
    return 40;
}

uint32_t fx_rate_repeat_multiplier(uint32_t hold_count) {
    if (hold_count < 16) return 1;
    if (hold_count < 40) return 10;
    return 100;
}

uint32_t fx_app_repeat_delay_ms(const fx_app_t *app) {
    return app->hold_dir ? fx_repeat_interval_ms(app->hold_count) : 0;
}

// Add a signed delta and clamp to [lo, hi]. Never wraps.
static uint32_t clamp_add(uint32_t v, int dir, uint32_t delta, uint32_t lo, uint32_t hi) {
    if (dir > 0) {
        v = (hi - v < delta) ? hi : v + delta;
    } else if (dir < 0) {
        v = (v - lo < delta) ? lo : v - delta;
    }
    return v;
}

static void stop_hold(fx_app_t *app) {
    app->hold_dir = 0;
    app->hold_count = 0;
}

// One UP/DOWN step on the current screen. `mult` scales the rate step while held.
static uint32_t step(fx_app_t *app, int dir, uint32_t mult) {
    switch (app->screen) {
    case FX_SCREEN_CONVERT: {
        uint32_t before = app->amount[app->pair];
        app->amount[app->pair] = clamp_add(before, dir,
            fx_step_value(app->step_idx[app->pair]), 0, FX_AMOUNT_MAX);
        return app->amount[app->pair] != before ? FX_EFFECT_REDRAW : FX_EFFECT_NONE;
    }
    case FX_SCREEN_PICK_PAIR: {
        // Two rows, clamped: UP selects the upper row, DOWN the lower.
        fx_pair_t before = app->edit_pair;
        app->edit_pair = dir < 0 ? FX_PAIR_KRW : FX_PAIR_MYR;
        return app->edit_pair != before ? FX_EFFECT_REDRAW : FX_EFFECT_NONE;
    }
    case FX_SCREEN_EDIT_RATE: {
        uint32_t before = app->edit_rate;
        app->edit_rate = clamp_add(before, dir, mult, FX_RATE_TICKS_MIN, FX_RATE_TICKS_MAX);
        return app->edit_rate != before ? FX_EFFECT_REDRAW : FX_EFFECT_NONE;
    }
    case FX_SCREEN_MENU: {
        // UP moves to the row above, DOWN below; clamped, never wraps.
        uint8_t before = app->menu_row;
        if (dir > 0 && app->menu_row > 0) app->menu_row--;
        if (dir < 0 && app->menu_row + 1 < FX_MENU_COUNT) app->menu_row++;
        return app->menu_row != before ? FX_EFFECT_REDRAW : FX_EFFECT_NONE;
    }
    }
    return FX_EFFECT_NONE;
}

static uint32_t go(fx_app_t *app, fx_screen_t screen) {
    stop_hold(app);
    app->screen = screen;
    return FX_EFFECT_SCREEN | FX_EFFECT_REDRAW;
}

static uint32_t ok_click(fx_app_t *app) {
    switch (app->screen) {
    case FX_SCREEN_CONVERT:
        app->step_idx[app->pair] = (uint8_t)((app->step_idx[app->pair] + 1) % FX_STEP_COUNT);
        return FX_EFFECT_REDRAW;
    case FX_SCREEN_PICK_PAIR:
        app->edit_rate = app->rate[app->edit_pair];
        return go(app, FX_SCREEN_EDIT_RATE);
    case FX_SCREEN_EDIT_RATE:
        app->rate[app->edit_pair] = app->edit_rate;
        app->pair = app->edit_pair;
        return go(app, FX_SCREEN_CONVERT) | FX_EFFECT_SAVE;
    case FX_SCREEN_MENU:
        if (app->menu_row == FX_MENU_SETTINGS) {
            app->edit_pair = app->pair;
            return go(app, FX_SCREEN_PICK_PAIR);
        }
        if (app->menu_row == FX_MENU_HOME) {
            stop_hold(app);
            app->screen = FX_SCREEN_CONVERT;   // reopen on the converter next time
            return FX_EFFECT_EXIT;
        }
        return go(app, FX_SCREEN_CONVERT);
    }
    return FX_EFFECT_NONE;
}

uint32_t fx_app_handle(fx_app_t *app, fx_input_t input) {
    switch (input) {
    case FX_IN_UP_PRESS:
    case FX_IN_DOWN_PRESS:
        stop_hold(app);
        return step(app, input == FX_IN_UP_PRESS ? 1 : -1, 1);
    case FX_IN_UP_LONG:
    case FX_IN_DOWN_LONG:
        // Short lists do not repeat.
        if (app->screen == FX_SCREEN_PICK_PAIR || app->screen == FX_SCREEN_MENU) {
            return FX_EFFECT_NONE;
        }
        app->hold_dir = input == FX_IN_UP_LONG ? 1 : -1;
        app->hold_count = 0;
        return FX_EFFECT_NONE;
    case FX_IN_RELEASE:
        stop_hold(app);
        return FX_EFFECT_NONE;
    case FX_IN_REPEAT: {
        if (!app->hold_dir) return FX_EFFECT_NONE;
        uint32_t fx = step(app, app->hold_dir, fx_rate_repeat_multiplier(app->hold_count));
        app->hold_count++;
        return fx;
    }
    case FX_IN_OK_CLICK:
        return ok_click(app);
    case FX_IN_OK_DOUBLE:
        // The driver merges two quick taps into one event. On the converter that
        // is two step changes; elsewhere one confirm is enough (a second would
        // jump straight past the rate screen without the user seeing it).
        if (app->screen == FX_SCREEN_CONVERT) {
            ok_click(app);
            return ok_click(app);
        }
        return ok_click(app);
    case FX_IN_OK_LONG:
        if (app->screen == FX_SCREEN_CONVERT) {
            app->menu_row = FX_MENU_SETTINGS;
            return go(app, FX_SCREEN_MENU);
        }
        return go(app, FX_SCREEN_CONVERT);   // close the menu / cancel settings without saving
    }
    return FX_EFFECT_NONE;
}

uint64_t fx_sgd_cents(uint32_t amount, uint32_t rate_ticks, uint32_t unit) {
    if (unit == 0) return 0;
    // amount * rate_ticks / 10000 SGD per unit -> cents = amount * rate_ticks / (unit * 100)
    const uint64_t num = (uint64_t)amount * rate_ticks;
    const uint64_t den = (uint64_t)unit * 100u;
    return (num + den / 2u) / den;
}

char *fx_format_grouped(uint64_t value, char *buf, size_t size) {
    char digits[24];
    int n = snprintf(digits, sizeof(digits), "%llu", (unsigned long long)value);
    char out[32];
    int o = 0;
    for (int i = 0; i < n; i++) {
        if (i > 0 && (n - i) % 3 == 0) out[o++] = ',';
        out[o++] = digits[i];
    }
    out[o] = '\0';
    snprintf(buf, size, "%s", out);
    return buf;
}

char *fx_format_cents(uint64_t cents, char *buf, size_t size) {
    char whole[32];
    fx_format_grouped(cents / 100u, whole, sizeof(whole));
    snprintf(buf, size, "%s.%02u", whole, (unsigned)(cents % 100u));
    return buf;
}

char *fx_format_rate(uint32_t rate_ticks, char *buf, size_t size) {
    snprintf(buf, size, "%lu.%04lu", (unsigned long)(rate_ticks / 10000u),
             (unsigned long)(rate_ticks % 10000u));
    return buf;
}
