/*
 * Latency probe. With SEVENCHORD_DEBUG_LATENCY_PIN the pin goes high when an
 * input event is produced (strum zone crossing or key press) and low once the
 * resulting MIDI message has been handed to the transport. The pulse width seen
 * on a logic analyzer or oscilloscope is the firmware's input-to-transport
 * latency; the BLE connection interval comes on top of it. Task context only.
 */
#ifndef SC_DEBUG_H
#define SC_DEBUG_H

#include "esp_err.h"
#include "sdkconfig.h"

#ifdef __cplusplus
extern "C" {
#endif

#if CONFIG_SEVENCHORD_DEBUG_LATENCY_PIN && !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT
esp_err_t sc_dbg_latency_init(void);
void sc_dbg_latency_rise(void);
void sc_dbg_latency_fall(void);
#else
static inline esp_err_t sc_dbg_latency_init(void)
{
    return ESP_OK;
}
static inline void sc_dbg_latency_rise(void)
{
}
static inline void sc_dbg_latency_fall(void)
{
}
#endif

#ifdef __cplusplus
}
#endif

#endif /* SC_DEBUG_H */
