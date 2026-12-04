#pragma once

#include <stdint.h>
#include <stdio.h>

/* Minimal stand-in for ESP-IDF error handling, so the ported app code keeps
 * its original structure. */

typedef int esp_err_t;

#define ESP_OK              0
#define ESP_FAIL            (-1)
#define ESP_ERR_NO_MEM      0x101
#define ESP_ERR_INVALID_ARG 0x102
#define ESP_ERR_INVALID_STATE 0x103

#define ESP_RETURN_ON_ERROR(x, tag, fmt, ...)                                        \
    do {                                                                             \
        const esp_err_t err_ = (x);                                                  \
        if (err_ != ESP_OK) {                                                        \
            printf("[%s] " fmt " (%d)\n", tag, err_);                                \
            return err_;                                                             \
        }                                                                            \
    } while (0)

#define ESP_RETURN_ON_FALSE(cond, err, tag, fmt, ...)                                 \
    do {                                                                             \
        if (!(cond)) {                                                               \
            printf("[%s] " fmt "\n", tag);                                           \
            return (err);                                                            \
        }                                                                            \
    } while (0)

#define ESP_RETURN_ON_ERROR_OR_NULL(x, tag, fmt, ...) ESP_RETURN_ON_ERROR(x, tag, fmt, ##__VA_ARGS__)
