/* Optional on-board test component. Link wrappers keep all test inputs and
 * metering outside the performance firmware. Only the audio task owns the sums. */
#include <math.h>
#include <stdatomic.h>
#include "driver/i2s_common.h"
#include "esp_log.h"
#include "sc_app.h"
#include "sc_tone.h"
#include "sdkconfig.h"

#if !CONFIG_SEVENCHORD_SPEAKER_PROJECTION || !CONFIG_SEVENCHORD_LIVE_VIEW
#error "Use the speaker and local-audio overlays for this test"
#endif

static const char *TAG = "audio_bench";
static const char *const labels[] = {"idle",     "chord_max", "chord_lower",  "note_lower",
                                     "note_max", "bells",     "silent_night", "rest"};
static atomic_uint request;
void __real_app_main(void);
void __wrap_app_main(void);
esp_err_t __real_i2s_channel_write(i2s_chan_handle_t ch, const void *src, size_t size, size_t *written, uint32_t ms);
esp_err_t __wrap_i2s_channel_write(i2s_chan_handle_t ch, const void *src, size_t size, size_t *written, uint32_t ms);

esp_err_t __wrap_i2s_channel_write(i2s_chan_handle_t ch, const void *src, size_t size, size_t *written, uint32_t ms)
{
    static unsigned previous, count, sum, squares;
    esp_err_t err = __real_i2s_channel_write(ch, src, size, written, ms);
    if (err != ESP_OK || written == NULL || *written != size)
        return err;
    unsigned stage = atomic_load(&request);
    if (stage != previous) {
        previous = stage;
        count = sum = squares = 0;
    }
    if (stage && count < SC_TONE_RATE) {
        const uint32_t *words = src;
        for (size_t i = 0; i + 1 < size / sizeof(*words) && count < SC_TONE_RATE; i += 2) {
            unsigned width = (unsigned)(__builtin_popcount(words[i]) + __builtin_popcount(words[i + 1]));
            sum += width;
            squares += width * width;
            ++count;
        }
        if (count == SC_TONE_RATE) {
            double mean = (double)sum / count;
            double rms = sqrt((double)squares / count - mean * mean);
            ESP_LOGI(TAG, "%s frames=%u ac_rms=%.3f", labels[stage], count, rms);
        }
    }
    return err;
}

static void pause_ms(unsigned ms)
{
    vTaskDelay(pdMS_TO_TICKS(ms));
}

static void button(sc_button_id_t id, bool pressed)
{
    button_event_t e = {.id = id, .pressed = pressed, .ms = sc_now_ms(), .t_us = sc_now_us()};
    ESP_ERROR_CHECK(xQueueSend(g_q_button, &e, pdMS_TO_TICKS(100)) == pdTRUE ? ESP_OK : ESP_ERR_TIMEOUT);
}

static void click(sc_button_id_t id, unsigned ms)
{
    button(id, true);
    pause_ms(ms);
    button(id, false);
}

static void level(unsigned stage)
{
    atomic_store(&request, stage);
    pause_ms(1250);
    atomic_store(&request, 0);
}

static void play_key(unsigned stage)
{
    button(SC_BTN_KEY_FIRST, true);
    pause_ms(120);
    level(stage);
    button(SC_BTN_KEY_FIRST, false);
    pause_ms(100);
}

static void volume(sc_button_id_t id)
{
    for (unsigned i = 0; i < 8; ++i) {
        click(id, 40);
        pause_ms(100);
    }
}

void __wrap_app_main(void)
{
    __real_app_main();
    pause_ms(1200);
    ESP_LOGI(TAG, "begin score_v2");
    play_key(1);
    volume(SC_BTN_VOL_DOWN);
    play_key(2);
    click(SC_BTN_MODE, 80);
    pause_ms(700);
    play_key(3);
    volume(SC_BTN_VOL_UP);
    play_key(4);
    for (unsigned stage = 5; stage <= 6; ++stage) {
        ESP_LOGI(TAG, "start %s", labels[stage]);
        click(SC_BTN_MODE, 3200);
        level(stage);
        pause_ms(stage == 5 ? 12500 : 25000);
        ESP_LOGI(TAG, "end %s", labels[stage]);
    }
    level(7);
    ESP_LOGI(TAG, "complete");
}
