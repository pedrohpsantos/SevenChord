/* Standalone, three-voice audio. I2S serializes PWM cells on D33; the clock pins stay internal. */
#include "sc_speaker.h"
#include <math.h>
#include <stdatomic.h>
#include <string.h>
#include "driver/gpio.h"
#include "driver/i2s_std.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_buzzer.h"
#include "sc_tone.h"
#include "sevenchord_pins.h"

#define AUDIO_FRAMES 96
#define MUSIC -1
#define BOOT_CHORD -2
static const char *TAG = "sc_speaker";

typedef struct {
    uint32_t strike[SC_TONE_VOICES];
    int8_t notes[SC_TONE_VOICES];
    uint8_t volume;
} music_t;

static QueueHandle_t s_music;
static i2s_chan_handle_t s_tx;
static atomic_int s_feedback = MUSIC;

void sc_speaker_update(const sc_engine_t *engine)
{
    if (s_music == NULL)
        return;
    music_t music = {.volume = engine->volume};
    for (size_t i = 0; i < SC_TONE_VOICES; ++i) {
        music.strike[i] = engine->str[i].deadline_ms;
        music.notes[i] = engine->str[i].active ? (int8_t)engine->str[i].note : -1;
    }
    xQueueOverwrite(s_music, &music);
}

static void set_sound(sc_tone_t *tone, const music_t *music, int feedback)
{
    float hz[SC_TONE_VOICES] = {0};
    static const int8_t boot_notes[] = {60, 64, 67};
    if (feedback > 0) {
        hz[0] = (float)feedback;
    } else if (feedback == MUSIC || feedback == BOOT_CHORD) {
        const int8_t *notes = feedback == MUSIC ? music->notes : boot_notes;
        for (size_t i = 0; i < SC_TONE_VOICES; ++i) {
            if (notes[i] >= 0)
                hz[i] = sc_midi_note_freq_hz((uint8_t)notes[i]);
        }
    }
    if (feedback == MUSIC || feedback == BOOT_CHORD) {
        for (size_t i = 0; i < SC_TONE_VOICES; ++i) {
            hz[i] = ldexpf(hz[i], CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT);
        }
    }
    sc_tone_set(tone, hz, music->volume);
}

static void audio_task(void *arg)
{
    (void)arg;
    music_t current = {.notes = {-1, -1, -1}, .volume = CONFIG_SEVENCHORD_VOLUME_INIT};
    sc_tone_t tone = {0};
#if CONFIG_SEVENCHORD_SPEAKER_PROJECTION
    tone.projection = true;
#endif
#if CONFIG_SEVENCHORD_BUZZER_PIANO
    tone.piano = true;
    ESP_LOGI(TAG, "passive buzzer: piano, %u Hz, %u voices", SC_TONE_RATE, SC_TONE_VOICES);
#endif
    int previous = MUSIC;
    uint32_t frames[AUDIO_FRAMES][2];
    unsigned measured = 0, max_us = 0, late = 0;
    uint32_t sum_us = 0;
    for (;;) {
        music_t update;
        const bool changed =
            xQueueReceive(s_music, &update, 0) == pdTRUE && memcmp(&update, &current, sizeof(update)) != 0;
        if (changed) {
            /* A repeated strum renews the deadline, even on an already sounding pitch. */
            for (size_t i = 0; i < SC_TONE_VOICES; ++i) {
                if (tone.piano && update.strike[i] != current.strike[i])
                    tone.key_down[i] = false;
            }
            current = update;
        }
        int feedback = atomic_load(&s_feedback);
        if (changed || feedback != previous) {
            set_sound(&tone, &current, feedback);
            previous = feedback;
        }
        /* One boot trial: measure synthesis wall time, including preemption, excluding DMA wait. */
        bool measure = feedback == BOOT_CHORD && measured < 64;
        int64_t start_us = measure ? esp_timer_get_time() : 0;
        for (size_t i = 0; i < AUDIO_FRAMES; ++i) {
            sc_tone_frame(&tone, frames[i]);
        }
        if (measure) {
            unsigned us = (unsigned)(esp_timer_get_time() - start_us);
            max_us = us > max_us ? us : max_us;
            sum_us += us;
            late += us >= AUDIO_FRAMES * 1000000u / SC_TONE_RATE;
            if (++measured == 64)
                ESP_LOGI(TAG, "boot render blocks=%u frames=%u mean_us=%u max_us=%u at_or_over_deadline=%u", measured,
                         (unsigned)AUDIO_FRAMES, (unsigned)(sum_us / measured), max_us, late);
        }
        size_t written = 0;
        esp_err_t err = i2s_channel_write(s_tx, frames, sizeof(frames), &written, 100);
        if (err != ESP_OK || written != sizeof(frames)) {
            ESP_LOGE(TAG, "audio DMA write: %s, %u bytes", esp_err_to_name(err), (unsigned)written);
            vTaskDelay(pdMS_TO_TICKS(100));
        }
    }
}

esp_err_t sc_buzzer_init(void)
{
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    channel.dma_desc_num = 3;
    channel.dma_frame_num = AUDIO_FRAMES;
    channel.auto_clear = true;
    const i2s_std_config_t cfg = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SC_TONE_RATE),
        .slot_cfg = I2S_STD_MSB_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {.mclk = I2S_GPIO_UNUSED,
                     .bclk = I2S_GPIO_UNUSED,
                     .ws = I2S_GPIO_UNUSED,
                     .dout = SC_PIN_BUZZER,
                     .din = I2S_GPIO_UNUSED},
    };
    esp_err_t err = i2s_new_channel(&channel, &s_tx, NULL);
    if (err != ESP_OK)
        return err;
    err = i2s_channel_init_std_mode(s_tx, &cfg);
    if (err == ESP_OK)
        err = gpio_input_enable(SC_PIN_BUZZER);
    if (err == ESP_OK) {
        s_music = xQueueCreate(1, sizeof(music_t));
        err = s_music != NULL ? ESP_OK : ESP_ERR_NO_MEM;
    }
    if (err == ESP_OK)
        err = i2s_channel_enable(s_tx);
    if (err == ESP_OK) {
        TaskHandle_t task;
        if (xTaskCreate(audio_task, "speaker_audio", 4096, NULL, 5, &task) == pdPASS) {
            sc_app_register_task(task, "speaker_audio");
            ESP_LOGI(TAG, "three voices at %u Hz on GPIO%d", SC_TONE_RATE, (int)SC_PIN_BUZZER);
            return ESP_OK;
        }
        err = ESP_ERR_NO_MEM;
        ESP_ERROR_CHECK_WITHOUT_ABORT(i2s_channel_disable(s_tx));
    }
    if (s_music != NULL) {
        vQueueDelete(s_music);
        s_music = NULL;
    }
    ESP_ERROR_CHECK_WITHOUT_ABORT(i2s_del_channel(s_tx));
    return err;
}

void sc_buzzer_status(const sc_beep_t *pattern, size_t count)
{
    if (s_music == NULL || pattern == NULL)
        return;
    for (size_t i = 0; i < count; ++i) {
        atomic_store(&s_feedback, pattern[i].hz);
        vTaskDelay(pdMS_TO_TICKS(pattern[i].on_ms));
        if (pattern[i].off_ms) {
            atomic_store(&s_feedback, 0);
            vTaskDelay(pdMS_TO_TICKS(pattern[i].off_ms));
        }
    }
    atomic_store(&s_feedback, MUSIC);
}

void sc_speaker_boot_chord(void)
{
    if (s_music == NULL)
        return;
    atomic_store(&s_feedback, BOOT_CHORD);
    vTaskDelay(pdMS_TO_TICKS(80));
    /* Read the actual output pad during the known chord, without changing its output route. */
    unsigned high = 0;
    for (unsigned i = 0; i < 128; ++i) {
        high += (unsigned)gpio_get_level(SC_PIN_BUZZER);
        esp_rom_delay_us(31 + i % 11);
    }
    ESP_LOGI(TAG, "boot C major; D33 readback: %u high, %u low", high, 128 - high);
    if (high == 0 || high == 128)
        ESP_LOGW(TAG, "no switching observed on speaker pad");
    vTaskDelay(pdMS_TO_TICKS(300));
    atomic_store(&s_feedback, MUSIC);
}
