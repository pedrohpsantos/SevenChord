/*
 * Simulation input (QEMU profile only, SEVENCHORD_SIM_SCRIPTED_INPUT): replaces the
 * GPIO, ADC and BLE hardware with a script that injects key, strum, hit, volume and
 * link events into the real queues. Everything downstream (engine task, transmit
 * task, arpeggiator, buzzer controller, feedback) runs unchanged, and the transmit
 * task logs each MIDI message it would have sent so a host-side script can check it.
 */
#ifndef SC_SIM_H
#define SC_SIM_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Returns ESP_OK without doing anything outside the simulation profile. */
esp_err_t sc_sim_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_SIM_H */
