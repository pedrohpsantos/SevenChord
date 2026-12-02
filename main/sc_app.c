#include "sc_app.h"

#include <stdatomic.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "sc_config.h"
#include "sdkconfig.h"

static const char *TAG = "sc_app";

QueueHandle_t g_q_button;
QueueHandle_t g_q_gesture;
QueueHandle_t g_q_link;
QueueHandle_t g_q_jingle;
EventGroupHandle_t g_sc_events;
static atomic_uint_fast8_t s_volume_level = CONFIG_SEVENCHORD_VOLUME_INIT;

esp_err_t sc_app_init(void)
{
    g_q_button = xQueueCreate(SC_Q_BUTTON_LEN, sizeof(button_event_t));
    g_q_gesture = xQueueCreate(SC_Q_GESTURE_LEN, sizeof(gesture_event_t));
    g_q_link = xQueueCreate(SC_Q_LINK_LEN, sizeof(bool));
    g_q_jingle = xQueueCreate(SC_Q_JINGLE_LEN, sizeof(sc_jingle_cmd_t));
    g_sc_events = xEventGroupCreate();
    if (g_q_button == NULL || g_q_gesture == NULL || g_q_link == NULL || g_q_jingle == NULL || g_sc_events == NULL) {
        ESP_LOGE(TAG, "out of memory creating queues/event group");
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

uint32_t sc_now_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

void sc_app_set_connected(bool connected)
{
    if (g_sc_events == NULL) {
        return;
    }
    if (connected) {
        xEventGroupSetBits(g_sc_events, SC_EVT_BLE_CONNECTED | SC_EVT_LINK_CHANGED);
    } else {
        xEventGroupClearBits(g_sc_events, SC_EVT_BLE_CONNECTED);
        xEventGroupSetBits(g_sc_events, SC_EVT_LINK_CHANGED);
    }
}

void sc_app_post_midi_link(bool up)
{
    if (g_q_link == NULL) {
        return;
    }
    /* The link queue is tiny and the engine drains it at once; if it is ever full the
     * newest state must win, so make room by dropping the oldest entry. */
    if (xQueueSend(g_q_link, &up, 0) != pdTRUE) {
        bool stale;
        (void)xQueueReceive(g_q_link, &stale, 0);
        if (xQueueSend(g_q_link, &up, 0) != pdTRUE) {
            ESP_LOGE(TAG, "link queue full, state change lost");
        }
    }
}

void sc_app_post_jingle_cmd(const sc_jingle_cmd_t *cmd)
{
    if (g_q_jingle == NULL || cmd == NULL) {
        return;
    }
    if (xQueueSend(g_q_jingle, cmd, 0) != pdTRUE) {
        sc_jingle_cmd_t stale;
        (void)xQueueReceive(g_q_jingle, &stale, 0);
        if (xQueueSend(g_q_jingle, cmd, 0) != pdTRUE) {
            ESP_LOGW(TAG, "jingle command queue full, command dropped");
        }
    }
}

void sc_app_set_volume_level(uint8_t volume)
{
    atomic_store_explicit(&s_volume_level, volume > 127u ? 127u : volume, memory_order_relaxed);
}

uint8_t sc_app_get_volume_level(void)
{
    return (uint8_t)atomic_load_explicit(&s_volume_level, memory_order_relaxed);
}

uint32_t sc_now_us(void)
{
    return (uint32_t)esp_timer_get_time();
}

#define MAX_REGISTERED_TASKS 10

static struct {
    TaskHandle_t task;
    const char *name;
} s_tasks[MAX_REGISTERED_TASKS];
static int s_task_count;

void sc_app_register_task(TaskHandle_t task, const char *name)
{
    if (task == NULL || s_task_count >= MAX_REGISTERED_TASKS) {
        return;
    }
    s_tasks[s_task_count].task = task;
    s_tasks[s_task_count].name = name;
    s_task_count++;
}

void sc_app_log_stacks(void)
{
    for (int i = 0; i < s_task_count; i++) {
        ESP_LOGI(TAG, "stack_free %-14s %u B", s_tasks[i].name, (unsigned)uxTaskGetStackHighWaterMark(s_tasks[i].task));
    }
}
