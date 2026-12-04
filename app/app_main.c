#include "app_main.h"

#include <stdio.h>
#include "pico/stdlib.h"
#include "alarm_audio.h"
#include "alarm_store.h"
#include "app_settings.h"
#include "app_storage.h"
#include "app_console.h"
#include "battery_monitor.h"
#include "board_display.h"
#include "board_power.h"
#include "rtc_pcf85063.h"
#include "study_store.h"
#include "study_ui.h"

static void require_ok(esp_err_t status, const char *operation)
{
    if (status == ESP_OK) {
        return;
    }
    for (;;) {
        printf("homework_timer: FAILED %s (%d)\n", operation, status);
        board_power_poll();
        sleep_ms(1000);
    }
}

void app_main(void)
{
    board_power_init();
    stdio_init_all();
    sleep_ms(1200);
    printf("\nHomeworkTimer-RP2350 starting\n");
    require_ok(board_display_init() ? ESP_OK : ESP_FAIL, "display");
    require_ok(rtc_pcf85063_init(), "RTC");
    rtc_datetime_t now;
    require_ok(rtc_pcf85063_read(&now) ? ESP_OK : ESP_FAIL, "RTC read");
    printf("RTC: %04u-%02u-%02u %02u:%02u:%02u\n", now.year, now.month,
           now.day, now.hour, now.minute, now.second);
    require_ok(app_storage_init(), "storage");
    require_ok(study_store_init(&now), "study store");
    require_ok(alarm_store_init(), "alarm store");
    require_ok(app_settings_init(), "settings");
    require_ok(battery_monitor_init(), "battery");
    if (alarm_audio_init() != ESP_OK) {
        printf("homework_timer: audio unavailable, screen reminders enabled\n");
    } else {
        const uint8_t volume = app_settings_volume();
        alarm_audio_set_volume(volume < 10 ? 0 : volume);
    }
    require_ok(study_ui_start(), "UI");
    board_display_run();
    board_display_backlight_set(app_settings_brightness());
    printf("HomeworkTimer ready; RAM storage resets on power loss\n");
    uint64_t next_status_us = time_us_64() + 10000000;
    for (;;) {
        board_power_poll();
        alarm_audio_poll();
        app_console_poll();
        sleep_ms(board_display_run());
        if (time_us_64() >= next_status_us) {
            printf("homework_timer: alive %llu s, audio %s\n",
                   (unsigned long long)(time_us_64() / 1000000),
                   alarm_audio_available() ? "ready" : "unavailable");
            next_status_us = time_us_64() + 10000000;
        }
    }
}
