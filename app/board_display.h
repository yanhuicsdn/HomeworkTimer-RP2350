#pragma once

#include <stdbool.h>
#include <stdint.h>
#include "esp_compat.h"

bool board_display_init(void);
void board_display_print_status(void);
void board_display_trace_touch(bool enabled);
void board_display_backlight_set(uint8_t percent);
esp_err_t board_display_set_sleeping(bool sleeping);
void board_display_block_touch_until_release(void);
uint32_t board_display_run(void);
