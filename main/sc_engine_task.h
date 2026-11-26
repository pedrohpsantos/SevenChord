/*
 * chord_engine task: blocks on a QueueSet of q_button, q_gesture and q_link,
 * feeds the pure sc_engine and forwards what it emits to the MIDI transmit
 * task. It is the only writer of the musical state. Start it before the
 * tasks that produce events (a queue can join a set only while empty).
 */
#ifndef SC_ENGINE_TASK_H
#define SC_ENGINE_TASK_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t sc_engine_task_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_ENGINE_TASK_H */
