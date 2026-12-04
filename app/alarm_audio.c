#include "alarm_audio.h"

#include <stdio.h>
#include "hardware/clocks.h"
#include "hardware/dma.h"
#include "hardware/irq.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "DEV_Config.h"
#include "board_config.h"
#include "board_power.h"
#include "alarm_i2s.pio.h"

#define AUDIO_SAMPLE_RATE 24000U
#define AUDIO_BUFFER_FRAMES 512U
#define AUDIO_I2C_ADDRESS 0x18
#define AUDIO_CLICK_FRAMES 1440U

static const int16_t s_sine[64] = {
    0, 3212, 6393, 9512, 12539, 15446, 18204, 20787,
    23170, 25330, 27245, 28898, 30273, 31356, 32138, 32610,
    32767, 32610, 32138, 31356, 30273, 28898, 27245, 25330,
    23170, 20787, 18204, 15446, 12539, 9512, 6393, 3212,
    0, -3212, -6393, -9512, -12539, -15446, -18204, -20787,
    -23170, -25330, -27245, -28898, -30273, -31356, -32138, -32610,
    -32767, -32610, -32138, -31356, -30273, -28898, -27245, -25330,
    -23170, -20787, -18204, -15446, -12539, -9512, -6393, -3212,
};

static const struct {
    uint16_t frequency;
    uint16_t duration_ms;
    uint16_t gap_ms;
} s_melody[] = {{523, 300, 90}, {659, 300, 90}, {784, 430, 130}, {659, 340, 720}};

static PIO s_pio = pio1;
static int s_sm = -1;
static int s_dma[2] = {-1, -1};
static uint32_t s_buffers[2][AUDIO_BUFFER_FRAMES * 2];
static volatile bool s_available;
static volatile bool s_playing;
static volatile uint32_t s_click_remaining;
static volatile uint8_t s_volume = 50;
static uint32_t s_phase;
static uint32_t s_note_frame;
static uint32_t s_note_index;
static uint64_t s_amp_off_after_us;

static bool codec_write(uint8_t address, uint8_t value)
{
    const uint8_t bytes[] = {address, value};
    return i2c_write_timeout_us(I2C_PORT, AUDIO_I2C_ADDRESS, bytes, sizeof(bytes),
                                false, 10000) == sizeof(bytes);
}

static int16_t next_sample(void)
{
    uint32_t frequency;
    uint32_t amplitude;
    if (s_playing) {
        const uint32_t duration = s_melody[s_note_index].duration_ms * 24U;
        const uint32_t total = duration + s_melody[s_note_index].gap_ms * 24U;
        const uint32_t position = s_note_frame++;
        frequency = s_melody[s_note_index].frequency;
        amplitude = 7000;
        if (position >= duration) {
            amplitude = 0;
        } else {
            if (position < 1680U) amplitude = amplitude * position / 1680U;
            if (duration - position < 2640U) amplitude = amplitude * (duration - position) / 2640U;
        }
        if (s_note_frame >= total) {
            s_note_frame = 0;
            s_note_index = (s_note_index + 1) % (sizeof(s_melody) / sizeof(s_melody[0]));
        }
    } else if (s_click_remaining > 0) {
        const uint32_t position = AUDIO_CLICK_FRAMES - s_click_remaining;
        frequency = 880;
        amplitude = 4000U * s_click_remaining / AUDIO_CLICK_FRAMES;
        if (position < 120U) amplitude = amplitude * position / 120U;
        --s_click_remaining;
    } else {
        return 0;
    }
    const int32_t sample = (int32_t)s_sine[s_phase >> 26] * (int32_t)amplitude / 32767;
    s_phase += (uint32_t)(((uint64_t)frequency << 32) / AUDIO_SAMPLE_RATE);
    return (int16_t)(sample * s_volume / 100);
}

static void fill_buffer(uint index)
{
    for (uint frame = 0; frame < AUDIO_BUFFER_FRAMES; ++frame) {
        const uint32_t sample = (uint32_t)(uint16_t)next_sample() << 16;
        s_buffers[index][frame * 2] = sample;
        s_buffers[index][frame * 2 + 1] = sample;
    }
}

static void audio_dma_irq(void)
{
    for (uint index = 0; index < 2; ++index) {
        if (!dma_channel_get_irq1_status(s_dma[index])) continue;
        dma_channel_acknowledge_irq1(s_dma[index]);
        fill_buffer(index);
        dma_channel_set_read_addr(s_dma[index], s_buffers[index], false);
        dma_channel_set_trans_count(s_dma[index], AUDIO_BUFFER_FRAMES * 2, false);
    }
}

esp_err_t alarm_audio_init(void)
{
    board_power_set_speaker(false);
    if (!codec_write(0x00, 0x1F)) return ESP_FAIL;
    sleep_ms(20);
    static const uint8_t registers[][2] = {
        {0x00, 0x00}, {0x00, 0x80}, {0x01, 0xBF}, {0x02, 0x10},
        {0x03, 0x10}, {0x04, 0x10}, {0x05, 0x00}, {0x06, 0x03},
        {0x07, 0x00}, {0x08, 0xFF}, {0x09, 0x10}, {0x0A, 0x10},
        {0x0D, 0x01}, {0x0E, 0x02}, {0x12, 0x00}, {0x13, 0x10},
        {0x1C, 0x6A}, {0x37, 0x08}, {0x31, 0x00}, {0x32, 0xFF},
    };
    for (uint index = 0; index < sizeof(registers) / sizeof(registers[0]); ++index) {
        if (!codec_write(registers[index][0], registers[index][1])) return ESP_FAIL;
    }
    if (!pio_can_add_program(s_pio, &alarm_i2s_program)) return ESP_ERR_NO_MEM;
    s_sm = pio_claim_unused_sm(s_pio, false);
    if (s_sm < 0) return ESP_ERR_NO_MEM;
    s_dma[0] = dma_claim_unused_channel(false);
    s_dma[1] = dma_claim_unused_channel(false);
    if (s_dma[0] < 0 || s_dma[1] < 0) {
        if (s_dma[0] >= 0) dma_channel_unclaim(s_dma[0]);
        if (s_dma[1] >= 0) dma_channel_unclaim(s_dma[1]);
        pio_sm_unclaim(s_pio, s_sm);
        return ESP_ERR_NO_MEM;
    }

    const uint offset = pio_add_program(s_pio, &alarm_i2s_program);
    pio_gpio_init(s_pio, BOARD_AUDIO_DATA_PIN);
    pio_gpio_init(s_pio, BOARD_AUDIO_BCLK_PIN);
    pio_gpio_init(s_pio, BOARD_AUDIO_LRCLK_PIN);
    pio_sm_set_consecutive_pindirs(s_pio, s_sm, BOARD_AUDIO_DATA_PIN, 1, true);
    pio_sm_set_consecutive_pindirs(s_pio, s_sm, BOARD_AUDIO_BCLK_PIN, 2, true);
    pio_sm_config config = alarm_i2s_program_get_default_config(offset);
    sm_config_set_out_pins(&config, BOARD_AUDIO_DATA_PIN, 1);
    sm_config_set_sideset_pins(&config, BOARD_AUDIO_BCLK_PIN);
    sm_config_set_out_shift(&config, false, true, 32);
    sm_config_set_fifo_join(&config, PIO_FIFO_JOIN_TX);
    sm_config_set_clkdiv(&config, (float)clock_get_hz(clk_sys) / (AUDIO_SAMPLE_RATE * 128U));
    pio_sm_init(s_pio, s_sm, offset + alarm_i2s_offset_entry, &config);

    for (uint index = 0; index < 2; ++index) {
        dma_channel_config dma_config = dma_channel_get_default_config(s_dma[index]);
        channel_config_set_transfer_data_size(&dma_config, DMA_SIZE_32);
        channel_config_set_read_increment(&dma_config, true);
        channel_config_set_write_increment(&dma_config, false);
        channel_config_set_dreq(&dma_config, pio_get_dreq(s_pio, s_sm, true));
        channel_config_set_chain_to(&dma_config, s_dma[1 - index]);
        dma_channel_configure(s_dma[index], &dma_config, &s_pio->txf[s_sm],
                              s_buffers[index], AUDIO_BUFFER_FRAMES * 2, false);
        dma_channel_acknowledge_irq1(s_dma[index]);
        dma_channel_set_irq1_enabled(s_dma[index], true);
    }
    irq_set_exclusive_handler(DMA_IRQ_1, audio_dma_irq);
    irq_set_enabled(DMA_IRQ_1, true);
    dma_start_channel_mask(1u << s_dma[0]);
    pio_sm_set_enabled(s_pio, s_sm, true);
    s_available = true;
    printf("alarm_audio: ES8311 ready, 24kHz I2S via PIO1, amp GPIO0\n");
    return ESP_OK;
}

esp_err_t alarm_audio_set_volume(uint8_t volume)
{
    if (volume > 100) return ESP_ERR_INVALID_ARG;
    if (!s_available) return ESP_ERR_INVALID_STATE;
    s_volume = volume;
    if (volume == 0) board_power_set_speaker(false);
    return ESP_OK;
}

esp_err_t alarm_audio_start(void)
{
    if (!s_available) return ESP_ERR_INVALID_STATE;
    const uint32_t interrupts = save_and_disable_interrupts();
    if (!s_playing) {
        s_note_index = 0;
        s_note_frame = 0;
        s_phase = 0;
        s_click_remaining = 0;
        s_playing = true;
    }
    restore_interrupts(interrupts);
    board_power_set_speaker(s_volume != 0);
    return ESP_OK;
}

esp_err_t alarm_audio_click(void)
{
    if (!s_available || s_playing) return ESP_ERR_INVALID_STATE;
    const uint32_t interrupts = save_and_disable_interrupts();
    if (s_click_remaining == 0) {
        s_phase = 0;
        s_click_remaining = AUDIO_CLICK_FRAMES;
    }
    restore_interrupts(interrupts);
    s_amp_off_after_us = time_us_64() + 180000;
    board_power_set_speaker(s_volume != 0);
    return ESP_OK;
}

void alarm_audio_stop(void)
{
    const uint32_t interrupts = save_and_disable_interrupts();
    s_playing = false;
    s_click_remaining = 0;
    restore_interrupts(interrupts);
    board_power_set_speaker(false);
}

void alarm_audio_poll(void)
{
    if (!s_available) return;
    if (!dma_channel_is_busy(s_dma[0]) && !dma_channel_is_busy(s_dma[1])) {
        s_available = false;
        alarm_audio_stop();
        printf("alarm_audio: DMA underrun; screen reminders remain enabled\n");
    } else if (!s_playing && s_click_remaining == 0 && time_us_64() >= s_amp_off_after_us) {
        board_power_set_speaker(false);
    }
}

bool alarm_audio_available(void)
{
    return s_available;
}
