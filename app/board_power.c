#include "board_power.h"

#include <stdio.h>

#include "hardware/gpio.h"
#include "pico/stdlib.h"

#include "DEV_Config.h"
#include "board_config.h"

static const char *TAG = "board_power";

static volatile bool s_short_press_pending;
static bool s_armed;
static uint64_t s_pressed_since_us;

esp_err_t board_power_init(void)
{
    /* System power enable: hold the board on. */
    gpio_init(SYS_EN);
    gpio_set_dir(SYS_EN, GPIO_OUT);
    gpio_put(SYS_EN, 1);

    /* Power button: active-low input with pull-up. */
    gpio_init(SYS_OUT);
    gpio_set_dir(SYS_OUT, GPIO_IN);
    gpio_pull_up(SYS_OUT);

    s_armed = false;
    s_pressed_since_us = 0;
    s_short_press_pending = false;
    gpio_init(BOARD_AUDIO_AMP_PIN);
    gpio_set_dir(BOARD_AUDIO_AMP_PIN, GPIO_OUT);
    gpio_put(BOARD_AUDIO_AMP_PIN, false);
    return ESP_OK;
}

/* The RP2350 board drives the LCD directly over QSPI (reset is handled by
 * LCD_3IN49_Init); there is no separate display enable/reset GPIO. */
esp_err_t board_power_prepare_display(void)
{
    return ESP_OK;
}

esp_err_t board_power_reset_display(void)
{
    return ESP_OK;
}

esp_err_t board_power_set_speaker(bool enabled)
{
    gpio_put(BOARD_AUDIO_AMP_PIN, enabled);
    return ESP_OK;
}

static void do_shutdown(void)
{
    printf("%s: long press: releasing power latch\n", TAG);
    DEV_SET_PWM(0);
    gpio_put(BOARD_BACKLIGHT_ENABLE_PIN, false);
    board_power_set_speaker(false);
    gpio_put(SYS_EN, 0);
    for (;;) {
        /* Wait for the hardware power latch to drop. */
    }
}

void board_power_poll(void)
{
    const bool pressed = gpio_get(SYS_OUT) == 0;
    const uint64_t now = time_us_64();

    /* Starting from battery requires holding this same key. Do not arm
     * shutdown until that initial press has been released once. */
    if (!s_armed) {
        if (!pressed) {
            s_armed = true;
        }
        return;
    }

    if (pressed) {
        if (s_pressed_since_us == 0) {
            s_pressed_since_us = now;
        } else if (now - s_pressed_since_us >=
                   (uint64_t)BOARD_POWER_BUTTON_LONG_PRESS_MS * 1000ULL) {
            do_shutdown();
        }
    } else {
        if (s_pressed_since_us != 0) {
            const uint64_t duration = now - s_pressed_since_us;
            if (duration >= 50000 &&
                duration < (uint64_t)BOARD_POWER_BUTTON_LONG_PRESS_MS * 1000ULL) {
                s_short_press_pending = true;
            }
        }
        s_pressed_since_us = 0;
    }
}

bool board_power_take_short_press(void)
{
    bool pending = s_short_press_pending;
    s_short_press_pending = false;
    return pending;
}
