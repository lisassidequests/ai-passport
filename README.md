# FoloToy AI Passport: Currency Converter

An offline currency converter for the FoloToy AI Passport (ESP32-C3). It converts
**MYR to SGD** and **KRW to SGD** using rates you type in on the device. Rates are
saved to flash (NVS) and survive a reboot. No Wi-Fi is used.

## Screens and buttons

**Converter**: currency pair at the top, the foreign amount large in the middle,
the SGD result below it, the step size, and the rate in small text at the bottom.
Battery percentage is in the top-right corner.

| Button | Action |
| --- | --- |
| UP / DOWN press | Add / subtract the current step |
| UP / DOWN hold | Keep changing, faster the longer it is held |
| OK click | Cycle the step: 1, 10, 100, 1000 |
| OK hold | Open settings |

**Settings** has two steps:

1. **Choose pair**: UP / DOWN picks MYR or KRW, OK goes on, OK hold cancels.
2. **Set rate**: UP / DOWN changes the rate by 0.0001 SGD (holding speeds up to
   0.001 and then 0.01 per tick), OK saves and returns to the converter showing
   that pair, OK hold cancels without saving.

Rates are quoted as SGD for 1 MYR and SGD for 1,000 KRW, so both keep four
significant decimals.

## Placeholder rates

The first boot uses placeholder mid-market rates from a web lookup on
9 December 2026: 1 MYR = 0.3110 SGD and 1,000 KRW = 0.9793 SGD (1 SGD is about
1,021 KRW). Sources disagreed slightly, and a bank or money changer will quote a
worse rate, so set the real rates on the device before relying on the result.

## Build and flash

Follow [AGENTS.md](AGENTS.md). Validate with `./tools/validate.sh`; the firmware
image is written to `build/FoloToy-AI-Passport-full.bin`.

## Code layout

- `main/fx_model.c`: state machine, conversion and formatting (host-tested in
  `tests/test_fx_model.c`)
- `main/fx_store.c`: NVS persistence on a worker task
- `main/fx_ui.c`: the three LVGL screens, built once and never deleted
- `main/main.c`: startup, button queue and the app task
