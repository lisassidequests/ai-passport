// main/fx_store.c -- see fx_store.h.
#include "fx_store.h"

#include <stddef.h>

#include "esp_log.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define STORE_NAMESPACE "fxconv"
#define STORE_KEY       "rates"
#define STORE_MAGIC     0x46584331u   // "FXC1"
#define STORE_VERSION   1

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint32_t rate[FX_PAIR_COUNT];
    uint8_t pair;
    uint8_t reserved[3];
    uint32_t crc32;
} store_blob_t;

static const char *TAG = "fx_store";
static QueueHandle_t s_queue;
static nvs_handle_t s_nvs;
static bool s_ready;
static volatile bool s_error;

static uint32_t crc32_bytes(const void *data, size_t len) {
    const uint8_t *bytes = data;
    uint32_t crc = 0xFFFFFFFFu;
    for (size_t i = 0; i < len; i++) {
        crc ^= bytes[i];
        for (int bit = 0; bit < 8; bit++) {
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
        }
    }
    return ~crc;
}

static void save_task(void *arg) {
    (void)arg;
    store_blob_t blob;
    for (;;) {
        if (xQueueReceive(s_queue, &blob, portMAX_DELAY) != pdTRUE) continue;
        esp_err_t err = nvs_set_blob(s_nvs, STORE_KEY, &blob, sizeof(blob));
        if (err == ESP_OK) err = nvs_commit(s_nvs);
        if (err != ESP_OK) {
            s_error = true;
            ESP_LOGE(TAG, "save failed: %s", esp_err_to_name(err));
        } else {
            s_error = false;
            ESP_LOGI(TAG, "saved rates MYR=%lu KRW=%lu pair=%u",
                     (unsigned long)blob.rate[FX_PAIR_MYR],
                     (unsigned long)blob.rate[FX_PAIR_KRW], blob.pair);
        }
    }
}

bool fx_store_init(fx_app_t *app) {
    if (s_ready) return true;

    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS needs recovery: %s", esp_err_to_name(err));
        err = nvs_flash_erase();
        if (err == ESP_OK) err = nvs_flash_init();
    }
    if (err == ESP_OK) err = nvs_open(STORE_NAMESPACE, NVS_READWRITE, &s_nvs);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "NVS unavailable: %s", esp_err_to_name(err));
        s_error = true;
        return false;
    }

    store_blob_t blob;
    size_t size = sizeof(blob);
    err = nvs_get_blob(s_nvs, STORE_KEY, &blob, &size);
    if (err == ESP_OK && size == sizeof(blob) && blob.magic == STORE_MAGIC &&
        blob.version == STORE_VERSION && blob.size == sizeof(blob) &&
        blob.crc32 == crc32_bytes(&blob, offsetof(store_blob_t, crc32))) {
        fx_app_restore(app, blob.rate, blob.pair);
        ESP_LOGI(TAG, "restored rates MYR=%lu KRW=%lu pair=%u",
                 (unsigned long)app->rate[FX_PAIR_MYR],
                 (unsigned long)app->rate[FX_PAIR_KRW], (unsigned)app->pair);
    } else if (err == ESP_ERR_NVS_NOT_FOUND) {
        ESP_LOGI(TAG, "no saved rates yet; using placeholders");
    } else {
        ESP_LOGW(TAG, "saved rates unreadable (%s); using placeholders",
                 esp_err_to_name(err));
    }

    s_queue = xQueueCreate(1, sizeof(store_blob_t));
    if (!s_queue || xTaskCreate(save_task, "fx_save", 3072, NULL, 3, NULL) != pdPASS) {
        ESP_LOGE(TAG, "could not start save worker");
        s_error = true;
        return false;
    }
    s_ready = true;
    return true;
}

void fx_store_request_save(const fx_app_t *app) {
    if (!s_ready) {
        s_error = true;
        return;
    }
    store_blob_t blob = {
        .magic = STORE_MAGIC,
        .version = STORE_VERSION,
        .size = sizeof(store_blob_t),
        .pair = (uint8_t)app->pair,
    };
    for (int i = 0; i < FX_PAIR_COUNT; i++) blob.rate[i] = app->rate[i];
    blob.crc32 = crc32_bytes(&blob, offsetof(store_blob_t, crc32));
    // Depth-1 queue: a newer request replaces one that has not been written yet.
    (void)xQueueOverwrite(s_queue, &blob);
}

bool fx_store_has_error(void) {
    return s_error;
}
