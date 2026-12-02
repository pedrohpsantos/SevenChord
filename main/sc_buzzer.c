#include "sc_buzzer.h"

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "sevenchord_pins.h"

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
#include "driver/ledc.h"
#endif

static const char *TAG = "sc_buzzer";

#define BUZZER_MIN_HZ 20.0f
#define BUZZER_MAX_HZ 20000.0f
#define BUZZER_MAX_DUTY ((uint16_t)((1u << 10) - 1u))

static SemaphoreHandle_t s_mutex;
static float s_applied_hz = -1.0f; /* last music frequency actually driven; -1 = unknown */
static uint16_t s_applied_duty;

#if !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

#define BUZZER_MODE LEDC_LOW_SPEED_MODE
#define BUZZER_TIMER LEDC_TIMER_0
#define BUZZER_CHANNEL LEDC_CHANNEL_0
#define BUZZER_DUTY_BITS LEDC_TIMER_10_BIT

static esp_err_t hw_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = BUZZER_MODE,
        .duty_resolution = BUZZER_DUTY_BITS,
        .timer_num = BUZZER_TIMER,
        .freq_hz = 440,
        /* AUTO picked the 1 MHz REF_TICK clock for the initial 440 Hz, which caps a 10-bit timer at
         * ~976 Hz and made every note above B5 fail on the bench. APB (80 MHz) covers 76 Hz..78 kHz. */
        .clk_cfg = LEDC_USE_APB_CLK,
    };
    esp_err_t err = ledc_timer_config(&timer);
    if (err != ESP_OK) {
        return err;
    }
    const ledc_channel_config_t channel = {
        .gpio_num = SC_PIN_BUZZER,
        .speed_mode = BUZZER_MODE,
        .channel = BUZZER_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = BUZZER_TIMER,
        .duty = 0,
        .hpoint = 0,
    };
    return ledc_channel_config(&channel);
}

static void hw_stop(void)
{
    (void)ledc_stop(BUZZER_MODE, BUZZER_CHANNEL, 0);
}

static void hw_play(uint32_t hz, uint16_t duty)
{
    esp_err_t err = ledc_set_freq(BUZZER_MODE, BUZZER_TIMER, hz);
    if (err == ESP_OK) {
        err = ledc_set_duty(BUZZER_MODE, BUZZER_CHANNEL, duty);
    }
    if (err == ESP_OK) {
        err = ledc_update_duty(BUZZER_MODE, BUZZER_CHANNEL);
    }
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "cannot play %u Hz: %s", (unsigned)hz, esp_err_to_name(err));
        hw_stop();
    }
}

#else /* simulation: no LEDC, log the changes instead */

static esp_err_t hw_init(void)
{
    return ESP_OK;
}

static void hw_stop(void)
{
    ESP_LOGI(TAG, "SIM buzzer: silent");
}

static void hw_play(uint32_t hz, uint16_t duty)
{
    (void)duty;
    ESP_LOGI(TAG, "SIM buzzer: %u Hz", (unsigned)hz);
}

#endif

/* Linear scaling around CONFIG_SEVENCHORD_BUZZER_DUTY_PERCENT (8 % at volume 100, matching
 * 45cebc45), preserving loudness control on '-' / '+' without frequency-dependent overdrive. */
static uint16_t buzzer_duty_for_volume(uint8_t volume)
{
    if (volume == 0u) {
        return 0u;
    }
    const uint32_t vol = (volume > 127u) ? 127u : volume;
    const uint32_t max_safe = BUZZER_MAX_DUTY / 2u; /* <= 50 % */
    uint32_t duty =
        ((uint32_t)BUZZER_MAX_DUTY * (uint32_t)CONFIG_SEVENCHORD_BUZZER_DUTY_PERCENT * vol + 5000u) / 10000u;
    if (duty == 0u) {
        duty = 1u;
    }
    if (duty > max_safe) {
        duty = max_safe;
    }
    return (uint16_t)duty;
}

esp_err_t sc_buzzer_init(void)
{
    s_mutex = xSemaphoreCreateMutex();
    if (s_mutex == NULL) {
        return ESP_ERR_NO_MEM;
    }
    const esp_err_t err = hw_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "LEDC init failed: %s", esp_err_to_name(err));
        vSemaphoreDelete(s_mutex);
        s_mutex = NULL;
        return err;
    }
    hw_stop();
    ESP_LOGI(TAG, "LEDC buzzer ready on GPIO %d (duty=%d%%, octave=%+d, step=%d ms, gate=%d ms)", SC_PIN_BUZZER,
             CONFIG_SEVENCHORD_BUZZER_DUTY_PERCENT, CONFIG_SEVENCHORD_BUZZER_OCTAVE_SHIFT,
             CONFIG_SEVENCHORD_ARP_STEP_MS, CONFIG_SEVENCHORD_ARP_GATE_MS);
    return ESP_OK;
}

void sc_buzzer_music(float hz, uint8_t volume)
{
    if (s_mutex == NULL) {
        return;
    }
    /* Never wait: a status pattern holds the mutex and must not be delayed or interleaved. */
    if (xSemaphoreTake(s_mutex, 0) != pdTRUE) {
        return;
    }
    const bool audible = (hz >= BUZZER_MIN_HZ && hz <= BUZZER_MAX_HZ);
    const uint16_t duty = audible ? buzzer_duty_for_volume(volume) : 0u;
    if (duty == 0u) {
        if (s_applied_hz != 0.0f || s_applied_duty != 0u) {
            hw_stop();
            s_applied_hz = 0.0f;
            s_applied_duty = 0u;
        }
    } else if (hz != s_applied_hz || duty != s_applied_duty) {
        hw_play((uint32_t)(hz + 0.5f), duty);
        s_applied_hz = hz;
        s_applied_duty = duty;
    }
    xSemaphoreGive(s_mutex);
}

void sc_buzzer_status_at_level(const sc_beep_t *pattern, size_t count, uint8_t level)
{
    if (s_mutex == NULL || pattern == NULL) {
        return;
    }
    const uint8_t eff_level = (level < 18u) ? 18u : (level > 127u ? 127u : level);
    const uint16_t duty = buzzer_duty_for_volume(eff_level);
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    for (size_t i = 0; i < count; i++) {
        hw_play(pattern[i].hz, duty);
        vTaskDelay(pdMS_TO_TICKS(pattern[i].on_ms));
        hw_stop();
        if (pattern[i].off_ms > 0) {
            vTaskDelay(pdMS_TO_TICKS(pattern[i].off_ms));
        }
    }
    s_applied_hz = -1.0f; /* force the music path to re-drive the buzzer */
    s_applied_duty = 0u;
    xSemaphoreGive(s_mutex);
}

void sc_buzzer_status(const sc_beep_t *pattern, size_t count)
{
    sc_buzzer_status_at_level(pattern, count, CONFIG_SEVENCHORD_VOLUME_INIT);
}

void sc_buzzer_batch_begin(void)
{
}

void sc_buzzer_batch_end(void)
{
}

void sc_buzzer_note_on(uint8_t note, uint8_t velocity)
{
    (void)note;
    (void)velocity;
}

void sc_buzzer_note_off(uint8_t note)
{
    (void)note;
}

void sc_buzzer_all_notes_off(void)
{
}

void sc_buzzer_set_volume(uint8_t volume)
{
    (void)volume;
}

void sc_buzzer_set_muted(bool muted)
{
    (void)muted;
}
