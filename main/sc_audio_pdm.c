#include "sc_buzzer.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "driver/gpio.h"
#include "driver/i2s_pdm.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_mix.h"
#include "sdkconfig.h"
#include "sevenchord_pins.h"

static const char *TAG = "sc_audio_pdm";

#define AUDIO_BLOCK_FRAMES 256u /* 8 ms at 32 kHz */
#define AUDIO_WRITE_TIMEOUT_MS 100u
#define AUDIO_IDLE_WAIT_MS 50u
#define AUDIO_LOCK_TIMEOUT_MS 50u
#define AUDIO_ERR_LOG_MASK 0x3Fu

static i2s_chan_handle_t s_tx_chan;
static SemaphoreHandle_t s_mix_lock;
static SemaphoreHandle_t s_status_lock;
static TaskHandle_t s_audio_task;
static sc_mix_t s_mix;
static uint32_t s_write_errors;
static bool s_batch_locked;
static bool s_batch_dirty;

static const i2s_pdm_tx_gpio_config_t s_pdm_gpio = {
    .clk = I2S_GPIO_UNUSED,
    .dout = (gpio_num_t)SC_PIN_BUZZER,
    .invert_flags = {.clk_inv = false},
};

/* Drive GPIO 33 low while silent so no idle DC current flows through a magnetic buzzer or speaker. */
static void park_pin_low(void)
{
    (void)gpio_reset_pin((gpio_num_t)SC_PIN_BUZZER);
    (void)gpio_set_direction((gpio_num_t)SC_PIN_BUZZER, GPIO_MODE_OUTPUT);
    (void)gpio_set_level((gpio_num_t)SC_PIN_BUZZER, 0);
}

static bool enable_pdm_output(void)
{
    esp_err_t err = i2s_channel_reconfig_pdm_tx_gpio(s_tx_chan, &s_pdm_gpio);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PDM GPIO reconfig failed: %s", esp_err_to_name(err));
        return false;
    }
    err = i2s_channel_enable(s_tx_chan);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "PDM channel enable failed: %s", esp_err_to_name(err));
        park_pin_low();
        return false;
    }
    return true;
}

static void disable_pdm_output(void)
{
    static const int16_t silence[AUDIO_BLOCK_FRAMES] = {0};
    size_t written = 0;
    (void)i2s_channel_write(s_tx_chan, silence, sizeof(silence), &written, pdMS_TO_TICKS(AUDIO_WRITE_TIMEOUT_MS));
    const esp_err_t err = i2s_channel_disable(s_tx_chan);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "PDM channel disable failed: %s", esp_err_to_name(err));
    }
    park_pin_low();
}

static void wake_audio(void)
{
    if (s_audio_task != NULL) {
        xTaskNotifyGive(s_audio_task);
    }
}

static void audio_task(void *arg)
{
    (void)arg;
    int16_t pcm[AUDIO_BLOCK_FRAMES];
    bool running = false;

    for (;;) {
        bool active = false;
        if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
            active = sc_mix_is_active(&s_mix);
            if (active) {
                sc_mix_render(&s_mix, pcm, AUDIO_BLOCK_FRAMES);
            }
            xSemaphoreGive(s_mix_lock);
        }

        if (!active) {
            if (running) {
                disable_pdm_output();
                running = false;
            }
            (void)ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(AUDIO_IDLE_WAIT_MS));
            continue;
        }

        if (!running) {
            running = enable_pdm_output();
            if (!running) {
                vTaskDelay(pdMS_TO_TICKS(AUDIO_IDLE_WAIT_MS));
                continue;
            }
        }

        size_t written = 0;
        const esp_err_t err =
            i2s_channel_write(s_tx_chan, pcm, sizeof(pcm), &written, pdMS_TO_TICKS(AUDIO_WRITE_TIMEOUT_MS));
        if (err != ESP_OK) {
            s_write_errors++;
            if ((s_write_errors & AUDIO_ERR_LOG_MASK) == 1u) {
                ESP_LOGW(TAG, "PDM write failed (%s), %u error(s)", esp_err_to_name(err), (unsigned)s_write_errors);
            }
        }
    }
}

esp_err_t sc_buzzer_init(void)
{
    s_mix_lock = xSemaphoreCreateMutex();
    s_status_lock = xSemaphoreCreateMutex();
    if (s_mix_lock == NULL || s_status_lock == NULL) {
        return ESP_ERR_NO_MEM;
    }

    sc_mix_init(&s_mix, SC_MIX_DEFAULT_SAMPLE_RATE);
    if (!sc_mix_set_octave_shift(&s_mix, CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT)) {
        ESP_LOGW(TAG, "invalid octave shift %d, using 0", CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT);
    }
#if CONFIG_SEVENCHORD_BUZZER_JUST_INTONATION
    sc_mix_set_just_intonation(&s_mix, true);
#else
    sc_mix_set_just_intonation(&s_mix, false);
#endif
#if CONFIG_SEVENCHORD_SPEAKER_BOOST
    sc_mix_set_speaker_boost(&s_mix, true);
#endif
    sc_mix_set_volume(&s_mix, CONFIG_SEVENCHORD_VOLUME_INIT);
#if !CONFIG_SEVENCHORD_BUZZER_ARPEGGIO
    sc_mix_set_muted(&s_mix, true);
#endif

    i2s_chan_config_t chan_cfg = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    chan_cfg.dma_desc_num = 4;
    chan_cfg.dma_frame_num = AUDIO_BLOCK_FRAMES;
    chan_cfg.auto_clear = true;

    esp_err_t err = i2s_new_channel(&chan_cfg, &s_tx_chan, NULL);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S0 channel create failed: %s", esp_err_to_name(err));
        goto err_locks;
    }

    const i2s_pdm_tx_config_t pdm_cfg = {
        .clk_cfg = I2S_PDM_TX_CLK_DEFAULT_CONFIG(SC_MIX_DEFAULT_SAMPLE_RATE),
        .slot_cfg = I2S_PDM_TX_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = s_pdm_gpio,
    };
    err = i2s_channel_init_pdm_tx_mode(s_tx_chan, &pdm_cfg);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "I2S0 PDM TX init failed: %s", esp_err_to_name(err));
        goto err_chan;
    }
    park_pin_low();

    if (xTaskCreatePinnedToCore(audio_task, "audio_pdm", SC_STACK_AUDIO, NULL, SC_PRIO_AUDIO, &s_audio_task,
                                SC_CORE_SENSORS) != pdPASS) {
        err = ESP_ERR_NO_MEM;
        goto err_chan;
    }
    sc_app_register_task(s_audio_task, "audio_pdm");
    ESP_LOGI(TAG, "polyphonic PDM audio ready on GPIO %d (%u Hz, boost=%s, octave=%+d)", SC_PIN_BUZZER,
             (unsigned)SC_MIX_DEFAULT_SAMPLE_RATE, s_mix.speaker_boost ? "on" : "off", (int)s_mix.octave_shift);
    return ESP_OK;

err_chan:
    (void)i2s_del_channel(s_tx_chan);
    s_tx_chan = NULL;
err_locks:
    vSemaphoreDelete(s_mix_lock);
    vSemaphoreDelete(s_status_lock);
    s_mix_lock = NULL;
    s_status_lock = NULL;
    return err;
}

void sc_buzzer_music(float hz, uint8_t volume)
{
    (void)hz;
    (void)volume;
}

void sc_buzzer_batch_begin(void)
{
    if (s_mix_lock == NULL || s_batch_locked) {
        return;
    }
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        s_batch_locked = true;
        s_batch_dirty = false;
    }
}

void sc_buzzer_batch_end(void)
{
    if (!s_batch_locked) {
        return;
    }
    const bool dirty = s_batch_dirty;
    s_batch_locked = false;
    s_batch_dirty = false;
    xSemaphoreGive(s_mix_lock);
    if (dirty) {
        wake_audio();
    }
}

void sc_buzzer_note_on(uint8_t note, uint8_t velocity)
{
    if (s_mix_lock == NULL) {
        return;
    }
    if (s_batch_locked) {
        sc_mix_note_on(&s_mix, note, velocity);
        s_batch_dirty = true;
        return;
    }
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        sc_mix_note_on(&s_mix, note, velocity);
        xSemaphoreGive(s_mix_lock);
        wake_audio();
    }
}

void sc_buzzer_note_off(uint8_t note)
{
    if (s_mix_lock == NULL) {
        return;
    }
    if (s_batch_locked) {
        sc_mix_note_off(&s_mix, note);
        s_batch_dirty = true;
        return;
    }
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        sc_mix_note_off(&s_mix, note);
        xSemaphoreGive(s_mix_lock);
        wake_audio();
    }
}

void sc_buzzer_all_notes_off(void)
{
    if (s_mix_lock == NULL) {
        return;
    }
    if (s_batch_locked) {
        sc_mix_all_notes_off(&s_mix);
        s_batch_dirty = true;
        return;
    }
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        sc_mix_all_notes_off(&s_mix);
        xSemaphoreGive(s_mix_lock);
        wake_audio();
    }
}

void sc_buzzer_set_volume(uint8_t volume)
{
    if (s_mix_lock == NULL) {
        return;
    }
    if (s_batch_locked) {
        const uint8_t prev = s_mix.volume;
        sc_mix_set_volume(&s_mix, volume);
        if (s_mix.volume != prev) {
            s_batch_dirty = true;
        }
        return;
    }
    bool wake = false;
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        const uint8_t prev = s_mix.volume;
        sc_mix_set_volume(&s_mix, volume);
        wake = (s_mix.volume != prev);
        xSemaphoreGive(s_mix_lock);
    }
    if (wake) {
        wake_audio();
    }
}

void sc_buzzer_set_muted(bool muted)
{
    if (s_mix_lock == NULL) {
        return;
    }
    bool wake = false;
    if (xSemaphoreTake(s_mix_lock, pdMS_TO_TICKS(AUDIO_LOCK_TIMEOUT_MS)) == pdTRUE) {
        const bool prev = s_mix.muted;
        sc_mix_set_muted(&s_mix, muted);
        wake = (s_mix.muted != prev);
        xSemaphoreGive(s_mix_lock);
    }
    if (wake) {
        wake_audio();
    }
}

void sc_buzzer_status_at_level(const sc_beep_t *pattern, size_t count, uint8_t level)
{
    if (s_mix_lock == NULL || s_status_lock == NULL || pattern == NULL) {
        return;
    }
    xSemaphoreTake(s_status_lock, portMAX_DELAY);
    for (size_t i = 0; i < count; i++) {
        if (xSemaphoreTake(s_mix_lock, portMAX_DELAY) == pdTRUE) {
            sc_mix_set_status_tone_level(&s_mix, pattern[i].hz, level);
            xSemaphoreGive(s_mix_lock);
            wake_audio();
        }
        vTaskDelay(pdMS_TO_TICKS(pattern[i].on_ms));
        if (xSemaphoreTake(s_mix_lock, portMAX_DELAY) == pdTRUE) {
            sc_mix_set_status_tone(&s_mix, 0u);
            xSemaphoreGive(s_mix_lock);
            wake_audio();
        }
        if (pattern[i].off_ms > 0u) {
            vTaskDelay(pdMS_TO_TICKS(pattern[i].off_ms));
        }
    }
    xSemaphoreGive(s_status_lock);
}

void sc_buzzer_status(const sc_beep_t *pattern, size_t count)
{
    sc_buzzer_status_at_level(pattern, count, 127u);
}
