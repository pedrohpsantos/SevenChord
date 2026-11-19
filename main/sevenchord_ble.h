#ifndef SEVENCHORD_BLE_H
#define SEVENCHORD_BLE_H

#include "esp_err.h"

/**
 * Bring up the BLE MIDI peripheral.
 *
 * Initializes NVS and the default event loop, starts the ble_conn_mgr
 * connection manager, registers the BLE-MIDI GATT service with
 * esp_ble_conn_add_svc() (espressif/ble_midi 0.1.0~2 does not register it
 * itself), initializes the ble_midi profile and starts advertising as
 * "SevenChord". Notifications are enabled or disabled following the host's
 * CCCD writes. No MIDI messages are sent yet.
 *
 * @return ESP_OK, or the first error reported by the underlying component.
 *         On error everything initialized so far is released.
 */
esp_err_t sevenchord_ble_start(void);

#endif /* SEVENCHORD_BLE_H */
