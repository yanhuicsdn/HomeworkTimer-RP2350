#pragma once

#include <stdbool.h>

#include "esp_compat.h"

esp_err_t board_power_init(void);
esp_err_t board_power_prepare_display(void);
esp_err_t board_power_reset_display(void);
esp_err_t board_power_set_speaker(bool enabled);
bool board_power_take_short_press(void);

/* Non-blocking power-button state machine; call from the main loop. */
void board_power_poll(void);
