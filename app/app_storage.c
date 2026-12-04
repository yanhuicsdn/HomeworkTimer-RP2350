#include "app_storage.h"

#include <string.h>

#define APP_STORAGE_MAX_KEYS 8
#define APP_STORAGE_KEY_MAX  16

typedef struct {
    char key[APP_STORAGE_KEY_MAX];
    size_t len;
    bool used;
    uint8_t data[APP_STORAGE_MAX_SIZE];
} entry_t;

static entry_t s_entries[APP_STORAGE_MAX_KEYS];

static entry_t *find_entry(const char *key)
{
    for (int i = 0; i < APP_STORAGE_MAX_KEYS; ++i) {
        if (s_entries[i].used && strcmp(s_entries[i].key, key) == 0) {
            return &s_entries[i];
        }
    }
    return NULL;
}

esp_err_t app_storage_init(void)
{
    return ESP_OK; /* RAM backend needs no setup */
}

esp_err_t app_storage_read(const char *key, void *buf, size_t len)
{
    const entry_t *e = find_entry(key);
    if (e == NULL || e->len != len) {
        return ESP_FAIL;
    }
    memcpy(buf, e->data, len);
    return ESP_OK;
}

esp_err_t app_storage_write(const char *key, const void *buf, size_t len)
{
    ESP_RETURN_ON_FALSE(key != NULL && buf != NULL, ESP_ERR_INVALID_ARG, "storage", "null arg");
    ESP_RETURN_ON_FALSE(len <= APP_STORAGE_MAX_SIZE, ESP_ERR_INVALID_ARG, "storage", "too large");
    ESP_RETURN_ON_FALSE(strlen(key) < APP_STORAGE_KEY_MAX, ESP_ERR_INVALID_ARG, "storage",
                        "key too long");

    entry_t *e = find_entry(key);
    if (e == NULL) {
        for (int i = 0; i < APP_STORAGE_MAX_KEYS; ++i) {
            if (!s_entries[i].used) {
                e = &s_entries[i];
                break;
            }
        }
        if (e == NULL) {
            return ESP_FAIL; /* out of slots */
        }
        snprintf(e->key, sizeof(e->key), "%s", key);
        e->used = true;
    }
    memcpy(e->data, buf, len);
    e->len = len;
    return ESP_OK;
}
