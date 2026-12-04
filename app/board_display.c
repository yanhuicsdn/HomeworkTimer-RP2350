#include "board_display.h"

#include <stdio.h>
#include "hardware/dma.h"
#include "pico/stdlib.h"
#include "DEV_Config.h"
#include "LCD_3in49.h"
#include "Touch.h"
#include "qspi_pio.h"
#include "board_config.h"
#include "lvgl.h"

static lv_display_t *s_display;
static lv_indev_t *s_touch;
static uint16_t s_draw_buffer[BOARD_DRAW_BUFFER_PIXELS] __attribute__((aligned(4)));
static uint16_t s_frame_buffer[BOARD_LCD_WIDTH * BOARD_LCD_HEIGHT] __attribute__((aligned(4)));
static uint s_dma;
static uint32_t s_frame_count;
static uint32_t s_frame_time_us;
static uint8_t s_brightness = BOARD_BACKLIGHT_MAX;
static bool s_sleeping;
static bool s_block_touch;
static bool s_touch_pressed;
static lv_point_t s_touch_point;

static uint32_t tick_ms(void)
{
    return (uint32_t)(time_us_64() / 1000);
}

static void disp_flush_cb(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    if (!s_sleeping) {
        const uint32_t width = lv_area_get_width(area);
        const uint32_t height = lv_area_get_height(area);
        const uint16_t *source = (const uint16_t *)pixels;
        for (uint32_t row = 0; row < height; ++row) {
            for (uint32_t column = 0; column < width; ++column) {
                const uint32_t physical_x = BOARD_LCD_WIDTH - 1 - area->y1 - row;
                const uint32_t physical_y = area->x1 + column;
                s_frame_buffer[physical_y * BOARD_LCD_WIDTH + physical_x] =
                    __builtin_bswap16(source[row * width + column]);
            }
        }
        if (lv_display_flush_is_last(display)) {
            const uint64_t start_us = time_us_64();
            LCD_3IN49_SetWindows(0, 0, BOARD_LCD_WIDTH, BOARD_LCD_HEIGHT);
            QSPI_Select(qspi);
            QSPI_Pixel_Write(qspi, 0x2C);
            dma_channel_config config = dma_channel_get_default_config(s_dma);
            channel_config_set_transfer_data_size(&config, DMA_SIZE_8);
            channel_config_set_read_increment(&config, true);
            channel_config_set_write_increment(&config, false);
            channel_config_set_dreq(&config, pio_get_dreq(qspi.pio, qspi.sm, true));
            dma_channel_configure(s_dma, &config, &qspi.pio->txf[qspi.sm],
                                  s_frame_buffer, sizeof(s_frame_buffer), true);
            dma_channel_wait_for_finish_blocking(s_dma);
            QSPI_Deselect(qspi);
            s_frame_time_us = (uint32_t)(time_us_64() - start_us);
            ++s_frame_count;
        }
    }
    lv_display_flush_ready(display);
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = s_touch_point;
    data->state = s_touch_pressed && !s_block_touch && !s_sleeping
                      ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void touch_poll(void)
{
    Touch_Read_State();
    s_touch_pressed = TOUCH.Finger_Num >= 1;
    if (s_touch_pressed) {
        s_touch_point.x = TOUCH.Point1_x < BOARD_LCD_WIDTH
                              ? TOUCH.Point1_x : BOARD_LCD_WIDTH - 1;
        s_touch_point.y = TOUCH.Point1_y < BOARD_LCD_HEIGHT
                              ? TOUCH.Point1_y : BOARD_LCD_HEIGHT - 1;
    } else {
        s_block_touch = false;
    }
}

bool board_display_init(void)
{
    if (DEV_Module_Init() != 0) {
        return false;
    }
    DEV_SET_PWM(0);
    QSPI_GPIO_Init(qspi);
    gpio_put(BOARD_BACKLIGHT_ENABLE_PIN, false);
    QSPI_PIO_Init(qspi);
    QSPI_4Wrie_Mode(&qspi);
    LCD_3IN49_Init();
    s_dma = dma_tx;

    lv_init();
    lv_tick_set_cb(tick_ms);
    s_display = lv_display_create(BOARD_LCD_WIDTH, BOARD_LCD_HEIGHT);
    if (s_display == NULL) {
        return false;
    }
    lv_display_set_color_format(s_display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_rotation(s_display, LV_DISPLAY_ROTATION_270);
    lv_display_set_flush_cb(s_display, disp_flush_cb);
    lv_display_set_buffers(s_display, s_draw_buffer, NULL, sizeof(s_draw_buffer),
                           LV_DISPLAY_RENDER_MODE_PARTIAL);

    s_touch = lv_indev_create();
    if (s_touch == NULL) {
        return false;
    }
    lv_indev_set_type(s_touch, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(s_touch, touch_read_cb);
    lv_indev_set_display(s_touch, s_display);
    printf("board_display: ready (640x172, rotation 270, full-frame QSPI, SRAM buffers %u bytes)\n",
           (unsigned)(sizeof(s_draw_buffer) + sizeof(s_frame_buffer)));
    return true;
}

void board_display_print_status(void)
{
    printf("Display %s, full frames %lu, last transfer %lu us\n",
           s_sleeping ? "sleeping" : "awake", (unsigned long)s_frame_count,
           (unsigned long)s_frame_time_us);
}

void board_display_backlight_set(uint8_t percent)
{
    s_brightness = percent > BOARD_BACKLIGHT_MAX ? BOARD_BACKLIGHT_MAX : percent;
    const uint8_t level = s_sleeping ? 0 : s_brightness;
    DEV_SET_PWM(level);
    gpio_put(BOARD_BACKLIGHT_ENABLE_PIN, level > 0);
}

void board_display_block_touch_until_release(void)
{
    s_block_touch = true;
    if (s_touch != NULL) {
        lv_indev_wait_release(s_touch);
    }
}

esp_err_t board_display_set_sleeping(bool sleeping)
{
    if (s_display == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    s_sleeping = sleeping;
    board_display_block_touch_until_release();
    lv_indev_enable(s_touch, !sleeping);
    if (!sleeping) {
        lv_obj_invalidate(lv_screen_active());
        lv_refr_now(s_display);
    }
    board_display_backlight_set(s_brightness);
    return ESP_OK;
}

uint32_t board_display_run(void)
{
    static uint64_t last_touch_us;
    const uint64_t now_us = time_us_64();
    if (!s_sleeping && now_us - last_touch_us >= 20000) {
        last_touch_us = now_us;
        touch_poll();
    }
    const uint32_t delay_ms = lv_timer_handler();
    return delay_ms > BOARD_LVGL_TASK_MAX_MS ? BOARD_LVGL_TASK_MAX_MS : delay_ms;
}
