/*
 * Ten buttons (7 chord keys, volume -, volume +, joystick button) read with
 * pull-ups. Each edge raises a GPIO interrupt whose handler only notifies the
 * scan task; the task then samples every pin on a 1 ms esp_timer tick and
 * debounces it (SEVENCHORD_DEBOUNCE_SAMPLES equal samples), publishing
 * button_event_t on g_q_button. The 1 ms scan stops after 20 quiet scans, so
 * an idle instrument costs nothing.
 */
#ifndef SC_BUTTONS_H
#define SC_BUTTONS_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t sc_buttons_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_BUTTONS_H */
