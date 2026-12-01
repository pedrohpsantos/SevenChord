#include "sc_live_view.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"

typedef struct {
    int8_t mode;
    int8_t chord;
    int8_t shift;
    int8_t quality;
    int8_t notes[SC_CHORD_STRING_COUNT];
} view_state_t;

static QueueHandle_t s_state;
static atomic_int s_pitch = -1;

void sc_live_view_engine(const sc_engine_t *engine)
{
    if (s_state == NULL || engine == NULL) {
        return;
    }
    view_state_t view = {
        .mode = (int8_t)engine->mode,
        .chord = engine->chord,
        .shift = engine->shift,
        .quality = (int8_t)engine->quality,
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

static void view_task(void *arg)
{
    (void)arg;
    view_state_t previous = {0};
    int last_pitch = -2;
    TickType_t last_frame = 0;
    for (;;) {
        view_state_t v;
        if (xQueuePeek(s_state, &v, portMAX_DELAY) == pdTRUE) {
            const int pitch = atomic_load_explicit(&s_pitch, memory_order_relaxed);
            const TickType_t now = xTaskGetTickCount();
            if (pitch != last_pitch || memcmp(&v, &previous, sizeof(v)) != 0 ||
                now - last_frame >= pdMS_TO_TICKS(500)) {
                printf("~V1 %d %d %d %d %d %d %d %d %d %d %d\n", v.mode, v.chord, v.shift, v.quality, pitch, v.notes[0],
                       v.notes[1], v.notes[2], v.notes[3], v.notes[4], v.notes[5]);
                previous = v;
                last_pitch = pitch;
                last_frame = now;
            }
        }
        vTaskDelay(pdMS_TO_TICKS(20));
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
