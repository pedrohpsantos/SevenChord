#ifndef SEVENCHORD_BLE_H
#define SEVENCHORD_BLE_H

#include <stddef.h>

#include "esp_err.h"

/**
 * Bring up the BLE MIDI peripheral and, when CONFIG_SEVENCHORD_LIVE_VIEW is enabled,
 * the SevenChord Live View GATT service (Web Bluetooth telemetry + jingle commands).
 *
 * Initializes NVS and the default event loop, starts the ble_conn_mgr
 * connection manager, registers the BLE-MIDI GATT service with
 * esp_ble_conn_add_svc() (espressif/ble_midi 0.1.0~2 does not register it
 * itself), initializes the ble_midi profile and starts advertising as
 * "SevenChord". Notifications are enabled or disabled following the host's
 * CCCD writes. Only subscriptions on the MIDI characteristic affect the
 * musical link state (local audio muting).
 *
 * @return ESP_OK, or the first error reported by the underlying component.
 *         On error everything initialized so far is released.
 */
esp_err_t sevenchord_ble_start(void);

/**
 * Cache the latest "~V1 ...\n" frame for GATT reads and, if a Web Bluetooth viewer
 * has subscribed to notifications on the Live View state characteristic, push it
 * over BLE (automatically chunked to the negotiated ATT MTU). Safe from any task.
 */
void sevenchord_ble_notify_view(const char *line, size_t len);

#endif /* SEVENCHORD_BLE_H */
