#include "rtc_pcf85063.h"

#include <string.h>

#include "DEV_Config.h"

#define RTC_ADDRESS 0x51

static bool valid_datetime(const rtc_datetime_t *time)
{
    if (time == NULL || time->year < 2000 || time->year > 2099 ||
        time->month < 1 || time->month > 12 || time->weekday > 6 ||
        time->hour > 23 || time->minute > 59 || time->second > 59) {
        return false;
    }
    static const uint8_t month_days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const uint8_t max_day = month_days[time->month - 1] +
                            (time->month == 2 && time->year % 4 == 0);
    return time->day >= 1 && time->day <= max_day;
}

static uint8_t decode_bcd(uint8_t value)
{
    if ((value & 15) > 9 || (value >> 4) > 9) return UINT8_MAX;
    return (value >> 4) * 10 + (value & 15);
}

static uint8_t encode_bcd(uint8_t value)
{
    return (value / 10) * 16 + value % 10;
}

static const char *TAG = "rtc";

static int build_month(const char *name)
{
    static const char *const months[] = {
        "Jan", "Feb", "Mar", "Apr", "May", "Jun",
        "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
    };
    for (int i = 0; i < 12; ++i) {
        if (strncmp(name, months[i], 3) == 0) {
            return i + 1;
        }
    }
    return 1;
}

static int32_t days_from_civil(int year, unsigned month, unsigned day)
{
    year -= month <= 2;
    const int era = (year >= 0 ? year : year - 399) / 400;
    const unsigned year_of_era = (unsigned)(year - era * 400);
    const int adjusted_month = (int)month + (month > 2 ? -3 : 9);
    const unsigned day_of_year = (153U * (unsigned)adjusted_month + 2U) / 5U + day - 1U;
    const unsigned day_of_era =
        year_of_era * 365U + year_of_era / 4U - year_of_era / 100U + day_of_year;
    return (int32_t)(era * 146097 + (int)day_of_era - 719468);
}

static uint8_t sunday_weekday(int32_t civil_day)
{
    int weekday = (civil_day + 4) % 7;
    return (uint8_t)(weekday < 0 ? weekday + 7 : weekday);
}

esp_err_t rtc_pcf85063_init(void)
{
    const uint8_t control[] = {0x00, 0x01};
    if (i2c_write_timeout_us(I2C_PORT, RTC_ADDRESS, control, sizeof(control),
                             false, 10000) != sizeof(control)) {
        return ESP_FAIL;
    }

    /* First boot (or dead battery): seed the RTC from the build time. */
    rtc_datetime_t now;
    if (!rtc_pcf85063_read(&now)) {
        printf("%s: RTC invalid; initializing from firmware build time\n", TAG);
        return rtc_pcf85063_set_build_time();
    }
    return ESP_OK;
}

bool rtc_pcf85063_read(rtc_datetime_t *time)
{
    if (time == NULL) {
        return false;
    }
    const uint8_t address = 0x04;
    uint8_t registers[7];
    if (i2c_write_timeout_us(I2C_PORT, RTC_ADDRESS, &address, 1, true, 10000) != 1 ||
        i2c_read_timeout_us(I2C_PORT, RTC_ADDRESS, registers, sizeof(registers),
                            false, 10000) != sizeof(registers) || (registers[0] & 0x80)) {
        return false;
    }
    const rtc_datetime_t now = {
        .year = 2000U + decode_bcd(registers[6]),
        .month = decode_bcd(registers[5] & 0x1F),
        .day = decode_bcd(registers[3] & 0x3F),
        .weekday = registers[4] & 7,
        .hour = decode_bcd(registers[2] & 0x3F),
        .minute = decode_bcd(registers[1] & 0x7F),
        .second = decode_bcd(registers[0] & 0x7F),
    };
    if (!valid_datetime(&now)) return false;
    *time = now;
    return true;
}

esp_err_t rtc_pcf85063_set(const rtc_datetime_t *time)
{
    ESP_RETURN_ON_FALSE(valid_datetime(time), ESP_ERR_INVALID_ARG, TAG, "invalid time");
    const uint8_t registers[] = {
        0x04, encode_bcd(time->second), encode_bcd(time->minute), encode_bcd(time->hour),
        encode_bcd(time->day), time->weekday, encode_bcd(time->month),
        encode_bcd(time->year - 2000),
    };
    return i2c_write_timeout_us(I2C_PORT, RTC_ADDRESS, registers, sizeof(registers),
                                false, 10000) == sizeof(registers) ? ESP_OK : ESP_FAIL;
}

esp_err_t rtc_pcf85063_set_build_time(void)
{
    /* __DATE__ is "Mmm dd yyyy" (dd is space padded for single digit days),
     * __TIME__ is "HH:MM:SS". */
    char date[16];
    snprintf(date, sizeof(date), "%s", __DATE__);

    char month_name[4];
    int day = 1;
    unsigned year = 2026;
    if (sscanf(date, "%3s %d %u", month_name, &day, &year) != 3) {
        return ESP_FAIL;
    }

    rtc_datetime_t time = {
        .year = (uint16_t)year,
        .month = (uint8_t)build_month(month_name),
        .day = (uint8_t)day,
        .weekday = 0, /* patched below */
        .hour = (uint8_t)((__TIME__[0] - '0') * 10 + (__TIME__[1] - '0')),
        .minute = (uint8_t)((__TIME__[3] - '0') * 10 + (__TIME__[4] - '0')),
        .second = (uint8_t)((__TIME__[6] - '0') * 10 + (__TIME__[7] - '0')),
    };
    const int32_t civil_day = days_from_civil(time.year, time.month, time.day);
    time.weekday = sunday_weekday(civil_day);
    return rtc_pcf85063_set(&time);
}
