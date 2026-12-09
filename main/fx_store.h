// main/fx_store.h -- Saves the converter's rates and selected pair to NVS.
//
// Loading happens once at boot. Saving is queued to a small worker task so the
// input path never waits on a flash write.
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "fx_model.h"

// Opens NVS and restores saved rates and pair into `app` (which must already hold
// defaults from fx_app_init). Returns false if storage is unavailable; the app
// keeps working with defaults and fx_store_has_error() reports true.
bool fx_store_init(fx_app_t *app);

// Queue the current rates and pair for saving. Never blocks.
void fx_store_request_save(const fx_app_t *app);

// True after any load/save failure; the UI shows it next to the rate.
bool fx_store_has_error(void);
