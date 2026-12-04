#include "app_console.h"

#include <stdio.h>
#include <string.h>
#include "pico/stdlib.h"
#include "alarm_audio.h"
#include "battery_monitor.h"
#include "board_display.h"
#include "rtc_pcf85063.h"
#include "study_store.h"
#include "lvgl.h"

static void run_command(const char *command)
{
    if (strcmp(command, "status") == 0) {
        rtc_datetime_t now;
        if (rtc_pcf85063_read(&now)) {
            printf("RTC %04u-%02u-%02u %02u:%02u:%02u\n", now.year, now.month,
                   now.day, now.hour, now.minute, now.second);
        } else {
            printf("RTC read failed\n");
        }
        uint16_t millivolts;
        uint8_t percent;
        if (battery_monitor_read(&millivolts, &percent)) {
            printf("Battery %u mV (%u%%), USB CDC %s\n", millivolts, percent,
                   battery_monitor_usb_powered() ? "connected" : "disconnected");
        }
        lv_mem_monitor_t memory;
        lv_mem_monitor(&memory);
        printf("LVGL free %u bytes, largest %u, audio %s\n", (unsigned)memory.free_size,
               (unsigned)memory.free_biggest_size, alarm_audio_available() ? "ready" : "unavailable");
        board_display_print_status();
    } else if (strcmp(command, "touch on") == 0) {
        board_display_trace_touch(true);
    } else if (strcmp(command, "touch off") == 0) {
        board_display_trace_touch(false);
    } else if (strcmp(command, "beep") == 0) {
        printf("Audio click: %d\n", alarm_audio_click());
    } else if (strcmp(command, "stop") == 0) {
        alarm_audio_stop();
        printf("Audio stopped\n");
    } else if (strncmp(command, "time ", 5) == 0) {
        unsigned year, month, day, hour, minute, second;
        char trailing;
        if (sscanf(command + 5, "%u-%u-%u %u:%u:%u %c", &year, &month, &day,
                   &hour, &minute, &second, &trailing) != 6 || year < 2000 || year > 2099 ||
            month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 59) {
            printf("Usage: time YYYY-MM-DD HH:MM:SS\n");
            return;
        }
        rtc_datetime_t now = {.year = year, .month = month, .day = day,
                              .hour = hour, .minute = minute, .second = second};
        now.weekday = (study_monday_weekday(study_days_from_civil(year, month, day)) + 1) % 7;
        printf("Set RTC: %d\n", rtc_pcf85063_set(&now));
    } else if (command[0] != '\0') {
        printf("Commands: status | time YYYY-MM-DD HH:MM:SS | beep | stop | touch on/off\n");
    }
}

void app_console_poll(void)
{
    static char line[80];
    static size_t used;
    static bool overflow;
    for (uint count = 0; count < 80; ++count) {
        const int character = getchar_timeout_us(0);
        if (character == PICO_ERROR_TIMEOUT) break;
        if (character == '\r' || character == '\n') {
            if (overflow) {
                printf("Command too long\n");
            } else {
                line[used] = '\0';
                run_command(line);
            }
            used = 0;
            overflow = false;
        } else if (character >= 32 && character <= 126) {
            if (used < sizeof(line) - 1) line[used++] = (char)character;
            else overflow = true;
        }
    }
}
