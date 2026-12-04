#pragma once

#include <stdbool.h>
#include <stdint.h>

/* Board pin map (SYS_EN / SYS_OUT / LCD_BL_PIN / TOUCH_INT_PIN /
 * BAT_ADC / TOUCH_SDA_PIN / TOUCH_SCL_PIN / DEV_SDA_PIN / DEV_SCL_PIN ...)
 * comes from the Waveshare board header selected via PICO_BOARD. */
#include "boards/waveshare_rp2350_touch_lcd_3.49.h"

/* AXS15231B 3.49" strip panel, physical orientation 172 x 640.
 * The app renders in 640 x 172 landscape via LVGL rotation 270. */
#define BOARD_LCD_WIDTH       172
#define BOARD_LCD_HEIGHT      640
#define BOARD_FRAME_BUFFER_BYTES (BOARD_LCD_WIDTH * BOARD_LCD_HEIGHT * 2)

#define BOARD_DRAW_BUFFER_PIXELS (BOARD_LCD_HEIGHT * 12)

#define BOARD_AUDIO_AMP_PIN 0
#define BOARD_AUDIO_DATA_PIN 1
#define BOARD_AUDIO_BCLK_PIN 4
#define BOARD_AUDIO_LRCLK_PIN 5

/* LVGL tick and task pacing */
#define BOARD_LVGL_TICK_MS    5
#define BOARD_LVGL_TASK_MAX_MS 8

/* Backlight range 0..100 */
#define BOARD_BACKLIGHT_MAX   100
#define BOARD_BACKLIGHT_ENABLE_PIN 37

/* Power key: active-low. Short press = wake/lock; >=5s = power off. */
#define BOARD_POWER_BUTTON_LONG_PRESS_MS 5000

#define BOARD_BATTERY_DIVIDER_RATIO 3
