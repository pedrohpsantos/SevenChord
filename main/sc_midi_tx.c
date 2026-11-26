#include "sc_midi_tx.h"

#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_arp.h"
#include "sc_buzzer.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sdkconfig.h"

#if CONFIG_SEVENCHORD_BLE
#include "esp_ble_midi.h"
#endif

static const char *TAG = "sc_midi_tx";

#define TX_BATCH 16
#define TICK_MS 5          /* buzzer/arpeggio update period and idle wake-up */
#define LOCK_TIMEOUT_MS 50
#define LOG_MASK 0x3F

static sc_txq_t s_q;
static SemaphoreHandle_t s_lock;
static TaskHandle_t s_task;
static sc_arp_t s_arp;
static volatile bool s_link_up;
static uint32_t s_send_errors;
static uint32_t s_lock_failures;

void sc_midi_tx_set_link(bool up)
{
    s_link_up = up;
}

void sc_midi_tx_submit(const sc_midi_msg_t *msg)
{
    if (msg == NULL || s_lock == NULL) {
        return;
    }
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(LOCK_TIMEOUT_MS)) != pdTRUE) {
        s_lock_failures++;
        if ((s_lock_failures & LOG_MASK) == 1) {
            ESP_LOGE(TAG, "transmit queue lock timeout, %u message(s) lost", (unsigned)s_lock_failures);
        }
        return;
    }
    (void)sc_txq_push(&s_q, msg); /* a refused Note On is counted inside the queue */
    xSemaphoreGive(s_lock);
    xTaskNotifyGive(s_task);
}

static size_t drain(sc_midi_msg_t *out, size_t max)
{
    size_t n = 0;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(LOCK_TIMEOUT_MS)) != pdTRUE) {
        return 0;
    }
    while (n < max && sc_txq_pop(&s_q, &out[n])) {
        n++;
    }
    xSemaphoreGive(s_lock);
    return n;
}

static void update_arp(const sc_midi_msg_t *m)
{
    switch (m->type) {
    case SC_MIDI_NOTE_ON:
        sc_arp_note_on(&s_arp, m->d1);
        break;
    case SC_MIDI_NOTE_OFF:
        sc_arp_note_off(&s_arp, m->d1);
        break;
    case SC_MIDI_CC:
        if (m->d1 == SC_MIDI_CC_ALL_NOTES_OFF) {
            sc_arp_clear(&s_arp);
        }
        break;
    default:
        break;
    }
}

/* Hand a batch to the transport (BLE, or the log in the simulation). */
static void transmit(const sc_midi_msg_t *batch, size_t n)
{
    uint8_t bytes[TX_BATCH][3];
    const uint8_t *ptrs[TX_BATCH];
    uint8_t lens[TX_BATCH];
    uint16_t stamps[TX_BATCH];
    uint16_t count = 0;

#if CONFIG_SEVENCHORD_BLE
    const uint16_t stamp = esp_ble_midi_get_timestamp_ms();
#else
    const uint16_t stamp = 0;
#endif
    for (size_t i = 0; i < n; i++) {
        const size_t len = sc_midi_encode(&batch[i], bytes[count]);
        if (len == 0) {
            ESP_LOGE(TAG, "refusing to send an invalid MIDI message");
            continue;
        }
        ptrs[count] = bytes[count];
        lens[count] = (uint8_t)len;
        stamps[count] = stamp;
        count++;
    }
    if (count == 0) {
        return;
    }

#if CONFIG_SEVENCHORD_BLE
    size_t first_unsent = 0;
    if (!esp_ble_midi_is_notify_enabled()) {
        return; /* the host has not (or no longer) subscribed */
    }
    const esp_err_t err = esp_ble_midi_send_multi(ptrs, lens, stamps, count, &first_unsent);
    if (err != ESP_OK) {
        s_send_errors++;
        if ((s_send_errors & LOG_MASK) == 1) {
            ESP_LOGW(TAG, "BLE send failed (%s), %u of %u sent; %u error(s) so far", esp_err_to_name(err),
                     (unsigned)first_unsent, (unsigned)count, (unsigned)s_send_errors);
        }
    }
#else
    (void)stamps;
    (void)s_send_errors;
    for (uint16_t i = 0; i < count; i++) {
        ESP_LOGI(TAG, "SIM tx %02x %02x %02x", ptrs[i][0], ptrs[i][1], lens[i] > 2 ? ptrs[i][2] : 0);
    }
#endif
}

#if CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
/* Simulation only: log what the link-down state kept from reaching the host, so the host-side
 * check can account for every message instead of assuming it vanished. */
static void sim_skip(const sc_midi_msg_t *batch, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        uint8_t bytes[3] = {0, 0, 0};
        if (sc_midi_encode(&batch[i], bytes) != 0) {
            ESP_LOGI(TAG, "SIM skip %02x %02x %02x (link down)", bytes[0], bytes[1], bytes[2]);
        }
    }
}
#endif

#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
#define DIAG_PERIOD_MS 10000

/* Bench aid: queue pressure and stack headroom of this task, every 10 s. */
static void diag_report(void)
{
    uint32_t dropped = 0, cancelled = 0, overflow = 0;
    size_t depth = 0;
    if (xSemaphoreTake(s_lock, pdMS_TO_TICKS(LOCK_TIMEOUT_MS)) == pdTRUE) {
        dropped = s_q.dropped;
        cancelled = s_q.cancelled;
        overflow = s_q.overflow;
        depth = sc_txq_count(&s_q);
        xSemaphoreGive(s_lock);
    }
    ESP_LOGI(TAG, "diag txq depth=%u dropped=%u cancelled=%u overflow=%u send_errors=%u stack_free=%u B",
             (unsigned)depth, (unsigned)dropped, (unsigned)cancelled, (unsigned)overflow,
             (unsigned)s_send_errors, (unsigned)uxTaskGetStackHighWaterMark(NULL));
}
#endif

static void midi_tx_task(void *arg)
{
    (void)arg;
    uint32_t last_ms = sc_now_ms();
#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
    uint32_t last_diag_ms = last_ms;
#endif

    for (;;) {
        (void)ulTaskNotifyTake(pdTRUE, pdMS_TO_TICKS(TICK_MS));

        sc_midi_msg_t batch[TX_BATCH];
        size_t n;
        while ((n = drain(batch, TX_BATCH)) > 0) {
            for (size_t i = 0; i < n; i++) {
                update_arp(&batch[i]);
            }
            if (s_link_up) {
                transmit(batch, n);
            }
#if CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
            else {
                sim_skip(batch, n);
            }
#endif
            sc_dbg_latency_fall();
        }

        const uint32_t now = sc_now_ms();
        sc_buzzer_music(sc_arp_tick(&s_arp, now - last_ms));
        last_ms = now;
#if CONFIG_SEVENCHORD_DIAG_INPUT_LOG
        if (now - last_diag_ms >= DIAG_PERIOD_MS) {
            last_diag_ms = now;
            diag_report();
        }
#endif
    }
}

esp_err_t sc_midi_tx_start(void)
{
    sc_txq_init(&s_q);
    sc_arp_init(&s_arp, CONFIG_SEVENCHORD_ARP_STEP_MS);
    s_lock = xSemaphoreCreateMutex();
    if (s_lock == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreate(midi_tx_task, "midi_tx", SC_STACK_MIDI_TX, NULL, SC_PRIO_MIDI_TX, &s_task) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
