/*
 * Joystick strum acquisition: reads the Y axis on ADC1 every 1 ms (1 kHz,
 * vTaskDelayUntil) on core 1 and runs the pure sc_strum detector over it.
 * Every fired string becomes a gesture_event_t on g_q_gesture; a full queue
 * drops the newest gesture rather than delay the next sample.
 */
#ifndef SC_STRUM_TASK_H
#define SC_STRUM_TASK_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Fails (and logs why) on an invalid calibration or an ADC problem; the rest keeps running. */
esp_err_t sc_strum_task_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_STRUM_TASK_H */
