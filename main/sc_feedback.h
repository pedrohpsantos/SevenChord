/*
 * Audible state feedback (there is no display or LED): one beep = STRUM mode,
 * two beeps = BUTTON mode, high tone = BLE connected, low tone = disconnected.
 * The task sleeps on the event group and plays a pattern per notification.
 */
#ifndef SC_FEEDBACK_H
#define SC_FEEDBACK_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Start the feedback task. The first pattern is the "disconnected" tone. */
esp_err_t sc_feedback_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_FEEDBACK_H */
