#include "sc_live_view.h"

#include <fcntl.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_jingle.h"
#include "sdkconfig.h"
#if CONFIG_SEVENCHORD_BLE
#include "sevenchord_ble.h"
#endif

typedef struct {
    int8_t mode;
    int8_t chord;
    int8_t shift;
    int8_t quality;
    int8_t notes[SC_CHORD_STRING_COUNT];
    int8_t jingle;
    uint8_t repeat;
} view_state_t;

static QueueHandle_t s_state;
static atomic_int s_pitch = -1;

void sc_live_view_engine(const sc_engine_t *engine, int jingle_song, bool jingle_repeat)
{
    if (s_state == NULL || engine == NULL) {
        return;
    }
    view_state_t view = {
        .mode = (int8_t)engine->mode,
        .chord = engine->chord,
        .shift = engine->shift,
        .quality = (int8_t)engine->quality,
        .jingle = (int8_t)jingle_song,
        .repeat = jingle_repeat ? 1u : 0u,
    };
    for (size_t i = 0; i < SC_CHORD_STRING_COUNT; ++i) {
        view.notes[i] = engine->str[i].active ? (int8_t)engine->str[i].note : -1;
    }
    (void)xQueueOverwrite(s_state, &view);
}

void sc_live_view_pitch(int note)
{
    atomic_store_explicit(&s_pitch, note, memory_order_relaxed);
}

static void poll_usb_commands(char *buf, size_t *len)
{
    char chunk[16];
    const ssize_t n = read(STDIN_FILENO, chunk, sizeof(chunk));
    if (n <= 0) {
        return;
    }
    for (ssize_t i = 0; i < n; i++) {
        const char c = chunk[i];
        if (c == '\n' || c == '\r') {
            if (*len > 0u) {
                buf[*len] = '\0';
                sc_jingle_cmd_t cmd;
                if (sc_jingle_parse_cmd(buf, &cmd)) {
                    sc_app_post_jingle_cmd(&cmd);
                }
                *len = 0u;
            }
        } else if (*len < 31u) {
            buf[(*len)++] = c;
        }
    }
}

static void view_task(void *arg)
{
    (void)arg;
    const int flags = fcntl(STDIN_FILENO, F_GETFL, 0);
    if (flags >= 0) {
        (void)fcntl(STDIN_FILENO, F_SETFL, flags | O_NONBLOCK);
    }

    char rx_buf[32];
    size_t rx_len = 0;
    view_state_t previous = {0};
    int last_pitch = -2;
    TickType_t last_frame = 0;
    for (;;) {
        poll_usb_commands(rx_buf, &rx_len);
        view_state_t v;
        if (xQueuePeek(s_state, &v, pdMS_TO_TICKS(20)) == pdTRUE) {
            const int pitch = atomic_load_explicit(&s_pitch, memory_order_relaxed);
            const TickType_t now = xTaskGetTickCount();
            if (pitch != last_pitch || memcmp(&v, &previous, sizeof(v)) != 0 ||
                now - last_frame >= pdMS_TO_TICKS(500)) {
                char frame[64];
                const int n = snprintf(frame, sizeof(frame), "~V1 %d %d %d %d %d %d %d %d %d %d %d %d %u\n", v.mode,
                                       v.chord, v.shift, v.quality, pitch, v.notes[0], v.notes[1], v.notes[2],
                                       v.notes[3], v.notes[4], v.notes[5], v.jingle, (unsigned)v.repeat);
                if (n > 0 && (size_t)n < sizeof(frame)) {
                    (void)fwrite(frame, 1u, (size_t)n, stdout);
                    (void)fflush(stdout);
#if CONFIG_SEVENCHORD_BLE
                    sevenchord_ble_notify_view(frame, (size_t)n);
#endif
                }
                previous = v;
                last_pitch = pitch;
                last_frame = now;
            }
            vTaskDelay(pdMS_TO_TICKS(20));
        }
    }
}

esp_err_t sc_live_view_start(void)
{
    s_state = xQueueCreate(1, sizeof(view_state_t));
    if (s_state == NULL) {
        return ESP_ERR_NO_MEM;
    }
    TaskHandle_t task = NULL;
    if (xTaskCreate(view_task, "live_view", SC_STACK_LIVE_VIEW, NULL, SC_PRIO_LIVE_VIEW, &task) != pdPASS) {
        vQueueDelete(s_state);
        s_state = NULL;
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(task, "live_view");
    return ESP_OK;
}
