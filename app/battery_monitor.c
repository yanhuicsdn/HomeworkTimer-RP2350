#include "battery_monitor.h"

#include <stdio.h>

#include "hardware/adc.h"
#include "pico/stdlib.h"
#include "pico/stdio_usb.h"

#include "DEV_Config.h"
#include "board_config.h"

#define BATTERY_SAMPLE_COUNT 16
#define BATTERY_TRIM_COUNT   2

static uint8_t voltage_to_percent(uint16_t millivolts)
{
    /* Loaded one-cell Li-ion curve (same as the original app): 4.15 V is full
     * because the running board never reports an unloaded 4.20 V. */
    static const struct {
        uint16_t millivolts;
        uint8_t percent;
    } curve[] = {
        {3300, 0}, {3500, 6}, {3600, 14}, {3700, 28},
        {3750, 40}, {3800, 52}, {3850, 64}, {3900, 74},
        {4000, 88}, {4100, 96}, {4150, 100},
    };

    if (millivolts <= curve[0].millivolts) {
        return 0;
    }
    for (size_t index = 1; index < sizeof(curve) / sizeof(curve[0]); ++index) {
        if (millivolts <= curve[index].millivolts) {
            const uint16_t voltage_span = curve[index].millivolts - curve[index - 1].millivolts;
            const uint16_t voltage_offset = millivolts - curve[index - 1].millivolts;
            const uint8_t percent_span = curve[index].percent - curve[index - 1].percent;
            return curve[index - 1].percent +
                   (uint8_t)((uint32_t)voltage_offset * percent_span / voltage_span);
        }
    }
    return 100;
}

esp_err_t battery_monitor_init(void)
{
    /* DEV_Module_Init() already ran adc_init/adc_gpio_init/adc_select_input
     * for BAT_ADC; re-initializing is harmless and makes this module safe to
     * use standalone. */
    adc_init();
    adc_gpio_init(BAT_ADC);
    adc_select_input(BAT_CHANNEL);
    return ESP_OK;
}

bool battery_monitor_read(uint16_t *millivolts, uint8_t *percent)
{
    if (millivolts == NULL || percent == NULL) {
        return false;
    }

    uint32_t samples[BATTERY_SAMPLE_COUNT];
    adc_select_input(BAT_CHANNEL);
    for (uint index = 0; index < BATTERY_SAMPLE_COUNT; ++index) {
        const uint32_t sample = adc_read();
        uint position = index;
        while (position > 0 && samples[position - 1] > sample) {
            samples[position] = samples[position - 1];
            --position;
        }
        samples[position] = sample;
    }
    uint32_t sum = 0;
    for (uint index = BATTERY_TRIM_COUNT; index < BATTERY_SAMPLE_COUNT - BATTERY_TRIM_COUNT; ++index) {
        sum += samples[index];
    }
    const uint32_t count = BATTERY_SAMPLE_COUNT - 2U * BATTERY_TRIM_COUNT;
    const uint32_t raw_average = (sum + count / 2) / count;

    const uint32_t pin_millivolts =
        raw_average * 3300U / 4095U;
    uint32_t battery_millivolts = pin_millivolts * BOARD_BATTERY_DIVIDER_RATIO;
    if (battery_millivolts > UINT16_MAX) {
        battery_millivolts = UINT16_MAX;
    }

    *millivolts = (uint16_t)battery_millivolts;
    *percent = voltage_to_percent((uint16_t)battery_millivolts);
    return true;
}

bool battery_monitor_usb_powered(void)
{
    return stdio_usb_connected();
}
