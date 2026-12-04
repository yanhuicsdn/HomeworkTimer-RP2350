#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_compat.h"

/*
 * Small key/value blob store.
 *
 * v1: RAM-backed (data resets on power off). The API is shaped so a
 * non-volatile backend (Micro SD card on this board) can be dropped in
 * without touching the callers.
 */

#define APP_STORAGE_MAX_SIZE 512

esp_err_t app_storage_init(void);
esp_err_t app_storage_read(const char *key, void *buf, size_t len);
esp_err_t app_storage_write(const char *key, const void *buf, size_t len);
