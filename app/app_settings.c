#include "app_settings.h"

#include <string.h>

#include "app_storage.h"

#define SETTINGS_MAGIC   0x53455431U
#define SETTINGS_VERSION 1U
#define SETTINGS_KEY     "settings"

typedef struct {
    uint32_t magic;
    uint16_t version;
    uint16_t size;
    uint8_t button_sound;      /* default 1 */
    uint8_t volume;            /* default 100 */
    uint8_t brightness;        /* default 100 */
    uint8_t auto_lock_minutes; /* default 5 */
    uint8_t focus_minutes[3];  /* default 45 each */
} settings_blob_t;

static const char *TAG = "app_settings";
static settings_blob_t s_settings;

static bool valid_auto_lock_minutes(uint8_t minutes)
{
    return minutes == 0 || minutes == 1 || minutes == 5 || minutes == 10 ||
           minutes == 30;
}

static void apply_defaults(void)
{
    memset(&s_settings, 0, sizeof(s_settings));
    s_settings.magic = SETTINGS_MAGIC;
    s_settings.version = SETTINGS_VERSION;
    s_settings.size = sizeof(s_settings);
    s_settings.button_sound = 1;
    s_settings.volume = 100;
    s_settings.brightness = 100;
    s_settings.auto_lock_minutes = 5;
    s_settings.focus_minutes[0] = 45;
    s_settings.focus_minutes[1] = 45;
    s_settings.focus_minutes[2] = 45;
}

static esp_err_t save_settings(void)
{
    return app_storage_write(SETTINGS_KEY, &s_settings, sizeof(s_settings));
}

esp_err_t app_settings_init(void)
{
    const esp_err_t result = app_storage_read(SETTINGS_KEY, &s_settings,
                                              sizeof(s_settings));
    const bool valid = result == ESP_OK && s_settings.magic == SETTINGS_MAGIC &&
                       s_settings.version == SETTINGS_VERSION &&
                       s_settings.size == sizeof(s_settings);
    if (!valid) {
        apply_defaults();
        return save_settings();
    }
    if (s_settings.volume > 100) {
        s_settings.volume = 100;
    }
    if (s_settings.brightness < 10 || s_settings.brightness > 100) {
        s_settings.brightness = 100;
    }
    if (!valid_auto_lock_minutes(s_settings.auto_lock_minutes)) {
        s_settings.auto_lock_minutes = 5;
    }
    for (int i = 0; i < 3; ++i) {
        if (s_settings.focus_minutes[i] < 10 || s_settings.focus_minutes[i] > 90) {
            s_settings.focus_minutes[i] = 45;
        }
    }
    return ESP_OK;
}

bool app_settings_button_sound_enabled(void)
{
    return s_settings.button_sound != 0;
}

esp_err_t app_settings_set_button_sound(bool enabled)
{
    s_settings.button_sound = enabled ? 1 : 0;
    return save_settings();
}

uint8_t app_settings_volume(void)
{
    return s_settings.volume;
}

esp_err_t app_settings_set_volume(uint8_t volume)
{
    ESP_RETURN_ON_FALSE(volume <= 100, ESP_ERR_INVALID_ARG, TAG, "invalid volume");
    s_settings.volume = volume;
    return save_settings();
}

uint8_t app_settings_brightness(void)
{
    return s_settings.brightness;
}

esp_err_t app_settings_set_brightness(uint8_t brightness)
{
    ESP_RETURN_ON_FALSE(brightness >= 10 && brightness <= 100, ESP_ERR_INVALID_ARG, TAG,
                        "invalid brightness");
    s_settings.brightness = brightness;
    return save_settings();
}

uint8_t app_settings_auto_lock_minutes(void)
{
    return s_settings.auto_lock_minutes;
}

esp_err_t app_settings_set_auto_lock_minutes(uint8_t minutes)
{
    ESP_RETURN_ON_FALSE(valid_auto_lock_minutes(minutes), ESP_ERR_INVALID_ARG, TAG,
                        "invalid auto lock");
    s_settings.auto_lock_minutes = minutes;
    return save_settings();
}

uint8_t app_settings_focus_minutes(uint8_t subject)
{
    if (subject >= 3) return 45;
    return s_settings.focus_minutes[subject];
}

esp_err_t app_settings_set_focus_minutes(uint8_t subject, uint8_t minutes)
{
    ESP_RETURN_ON_FALSE(subject < 3, ESP_ERR_INVALID_ARG, TAG, "invalid subject");
    ESP_RETURN_ON_FALSE(minutes >= 10 && minutes <= 90, ESP_ERR_INVALID_ARG, TAG,
                        "invalid focus duration");
    s_settings.focus_minutes[subject] = minutes;
    return save_settings();
}
