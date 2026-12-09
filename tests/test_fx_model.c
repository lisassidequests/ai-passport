// Host test for main/fx_model.c: converter state machine, conversion and formatting.
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "fx_model.h"

static void test_conversion_and_format(void) {
    char buf[40];
    // 100 MYR at 0.3130 = 31.30 SGD
    assert(fx_sgd_cents(100, 3130, 1) == 3130);
    // 10,000 KRW at 0.9671 per 1000 = 9.671 -> 9.67 SGD
    assert(fx_sgd_cents(10000, 9671, 1000) == 967);
    // Rounding half up: 5 KRW at 0.9671/1000 = 0.0048 SGD -> 0 cents; 6 KRW -> 0.0058 -> 1 cent
    assert(fx_sgd_cents(5, 9671, 1000) == 0);
    assert(fx_sgd_cents(6, 9671, 1000) == 1);
    // Extreme values do not overflow
    assert(fx_sgd_cents(FX_AMOUNT_MAX, FX_RATE_TICKS_MAX, 1) == 99999890000ull);
    assert(fx_sgd_cents(1, 1, 0) == 0);

    assert(strcmp(fx_format_grouped(0, buf, sizeof buf), "0") == 0);
    assert(strcmp(fx_format_grouped(999, buf, sizeof buf), "999") == 0);
    assert(strcmp(fx_format_grouped(1000, buf, sizeof buf), "1,000") == 0);
    assert(strcmp(fx_format_grouped(9999999, buf, sizeof buf), "9,999,999") == 0);
    assert(strcmp(fx_format_cents(3130, buf, sizeof buf), "31.30") == 0);
    assert(strcmp(fx_format_cents(5, buf, sizeof buf), "0.05") == 0);
    assert(strcmp(fx_format_cents(123456789, buf, sizeof buf), "1,234,567.89") == 0);
    assert(strcmp(fx_format_rate(3130, buf, sizeof buf), "0.3130") == 0);
    assert(strcmp(fx_format_rate(9671, buf, sizeof buf), "0.9671") == 0);
    assert(strcmp(fx_format_rate(123456, buf, sizeof buf), "12.3456") == 0);
}

static void test_amount_steps_and_clamp(void) {
    fx_app_t app;
    fx_app_init(&app);
    assert(app.screen == FX_SCREEN_CONVERT && app.pair == FX_PAIR_MYR);
    assert(app.amount[FX_PAIR_MYR] == 100);
    assert(fx_step_value(app.step_idx[FX_PAIR_MYR]) == 1);

    assert(fx_app_handle(&app, FX_IN_UP_PRESS) == FX_EFFECT_REDRAW);
    assert(app.amount[FX_PAIR_MYR] == 101);

    // OK cycles 1 -> 10 -> 100 -> 1000 -> 1
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(fx_step_value(app.step_idx[FX_PAIR_MYR]) == 10);
    fx_app_handle(&app, FX_IN_OK_DOUBLE);   // merged double tap = two steps
    assert(fx_step_value(app.step_idx[FX_PAIR_MYR]) == 1000);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(fx_step_value(app.step_idx[FX_PAIR_MYR]) == 1);

    // Clamp at zero, no wrap
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_OK_CLICK);    // step 1000
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    assert(app.amount[FX_PAIR_MYR] == 0);
    assert(fx_app_handle(&app, FX_IN_DOWN_PRESS) == FX_EFFECT_NONE);

    // Clamp at the top
    app.amount[FX_PAIR_MYR] = FX_AMOUNT_MAX - 5;
    fx_app_handle(&app, FX_IN_UP_PRESS);
    assert(app.amount[FX_PAIR_MYR] == FX_AMOUNT_MAX);
}

static void test_hold_repeat(void) {
    fx_app_t app;
    fx_app_init(&app);
    assert(fx_app_repeat_delay_ms(&app) == 0);
    fx_app_handle(&app, FX_IN_UP_PRESS);            // 101
    fx_app_handle(&app, FX_IN_UP_LONG);
    assert(fx_app_repeat_delay_ms(&app) == 150);
    for (int i = 0; i < 30; i++) fx_app_handle(&app, FX_IN_REPEAT);
    assert(app.amount[FX_PAIR_MYR] == 131);
    assert(fx_app_repeat_delay_ms(&app) == 40);      // got faster
    fx_app_handle(&app, FX_IN_RELEASE);
    assert(fx_app_repeat_delay_ms(&app) == 0);
    assert(fx_app_handle(&app, FX_IN_REPEAT) == FX_EFFECT_NONE);
    assert(app.amount[FX_PAIR_MYR] == 131);

    assert(fx_repeat_interval_ms(0) > fx_repeat_interval_ms(10));
    assert(fx_repeat_interval_ms(10) > fx_repeat_interval_ms(30));
    assert(fx_rate_repeat_multiplier(0) == 1);
    assert(fx_rate_repeat_multiplier(20) == 10);
    assert(fx_rate_repeat_multiplier(50) == 100);
}

static void test_settings_flow(void) {
    fx_app_t app;
    fx_app_init(&app);

    // OK long opens the menu on its first row; OK there opens the pair picker
    uint32_t fx = fx_app_handle(&app, FX_IN_OK_LONG);
    assert(fx & FX_EFFECT_SCREEN);
    assert(app.screen == FX_SCREEN_MENU && app.menu_row == FX_MENU_SETTINGS);
    // The release after the long press is not a command
    assert(fx_app_handle(&app, FX_IN_RELEASE) == FX_EFFECT_NONE);
    assert(app.screen == FX_SCREEN_MENU);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(app.screen == FX_SCREEN_PICK_PAIR && app.edit_pair == FX_PAIR_MYR);

    // DOWN picks KRW, clamped; holding does not repeat on this screen
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    assert(app.edit_pair == FX_PAIR_KRW);
    assert(fx_app_handle(&app, FX_IN_DOWN_PRESS) == FX_EFFECT_NONE);
    fx_app_handle(&app, FX_IN_DOWN_LONG);
    assert(fx_app_repeat_delay_ms(&app) == 0);

    // OK goes to the rate editor for KRW
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(app.screen == FX_SCREEN_EDIT_RATE && app.edit_rate == 9793);
    fx_app_handle(&app, FX_IN_UP_PRESS);
    assert(app.edit_rate == 9794);
    // Holding speeds up by 10x and 100x per tick
    fx_app_handle(&app, FX_IN_DOWN_LONG);
    for (int i = 0; i < 16; i++) fx_app_handle(&app, FX_IN_REPEAT);   // -16
    fx_app_handle(&app, FX_IN_REPEAT);                                 // -10
    assert(app.edit_rate == 9794 - 16 - 10);
    fx_app_handle(&app, FX_IN_RELEASE);

    // OK long cancels: rate unchanged, pair unchanged
    fx_app_handle(&app, FX_IN_OK_LONG);
    assert(app.screen == FX_SCREEN_CONVERT);
    assert(app.rate[FX_PAIR_KRW] == 9793 && app.pair == FX_PAIR_MYR);

    // Full flow: pick KRW, set rate, save -> converter shows KRW
    fx_app_handle(&app, FX_IN_OK_LONG);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_UP_PRESS);
    fx = fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(fx & FX_EFFECT_SAVE);
    assert(app.screen == FX_SCREEN_CONVERT && app.pair == FX_PAIR_KRW);
    assert(app.rate[FX_PAIR_KRW] == 9794);
    assert(app.rate[FX_PAIR_MYR] == 3110);
    assert(fx_step_value(app.step_idx[FX_PAIR_KRW]) == 1000);

    // Switching back to MYR keeps both amounts
    app.amount[FX_PAIR_KRW] = 25000;
    fx_app_handle(&app, FX_IN_OK_LONG);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_UP_PRESS);
    assert(app.edit_pair == FX_PAIR_MYR);
    fx_app_handle(&app, FX_IN_OK_DOUBLE);     // merged double tap confirms once
    assert(app.screen == FX_SCREEN_EDIT_RATE);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(app.pair == FX_PAIR_MYR && app.amount[FX_PAIR_KRW] == 25000);

    // Rate clamps
    fx_app_handle(&app, FX_IN_OK_LONG);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    fx_app_handle(&app, FX_IN_OK_CLICK);
    app.edit_rate = FX_RATE_TICKS_MIN;
    assert(fx_app_handle(&app, FX_IN_DOWN_PRESS) == FX_EFFECT_NONE);
    assert(app.edit_rate == FX_RATE_TICKS_MIN);
}

static void test_menu(void) {
    fx_app_t app;
    fx_app_init(&app);
    app.amount[FX_PAIR_MYR] = 42;

    // Rows clamp at both ends; holding does not repeat
    fx_app_handle(&app, FX_IN_OK_LONG);
    assert(fx_app_handle(&app, FX_IN_UP_PRESS) == FX_EFFECT_NONE);
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    assert(app.menu_row == FX_MENU_HOME);
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    assert(app.menu_row == FX_MENU_BACK);
    assert(fx_app_handle(&app, FX_IN_DOWN_PRESS) == FX_EFFECT_NONE);
    fx_app_handle(&app, FX_IN_DOWN_LONG);
    assert(fx_app_repeat_delay_ms(&app) == 0);

    // Back closes the menu
    fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(app.screen == FX_SCREEN_CONVERT);

    // OK long on the menu also closes it
    fx_app_handle(&app, FX_IN_OK_LONG);
    fx_app_handle(&app, FX_IN_OK_LONG);
    assert(app.screen == FX_SCREEN_CONVERT);

    // Home exits; reopening starts on the converter with the amount kept
    fx_app_handle(&app, FX_IN_OK_LONG);
    assert(app.menu_row == FX_MENU_SETTINGS);   // menu always opens on the first row
    fx_app_handle(&app, FX_IN_DOWN_PRESS);
    uint32_t fx = fx_app_handle(&app, FX_IN_OK_CLICK);
    assert(fx == FX_EFFECT_EXIT);
    fx_app_open(&app);
    assert(app.screen == FX_SCREEN_CONVERT && app.amount[FX_PAIR_MYR] == 42);
}

static void test_restore(void) {
    fx_app_t app;
    fx_app_init(&app);
    const uint32_t good[FX_PAIR_COUNT] = { 3200, 9800 };
    fx_app_restore(&app, good, FX_PAIR_KRW);
    assert(app.rate[0] == 3200 && app.rate[1] == 9800 && app.pair == FX_PAIR_KRW);

    fx_app_init(&app);
    const uint32_t bad[FX_PAIR_COUNT] = { 0, FX_RATE_TICKS_MAX + 1 };
    fx_app_restore(&app, bad, 7);
    assert(app.rate[0] == 3110 && app.rate[1] == 9793 && app.pair == FX_PAIR_MYR);
}

int main(void) {
    test_conversion_and_format();
    test_amount_steps_and_clamp();
    test_hold_repeat();
    test_settings_flow();
    test_menu();
    test_restore();
    printf("test_fx_model: PASS\n");
    return 0;
}
