/*
 * Hit gesture detection (optional hardware). Two sources feed the same
 * refractory logic:
 *  - an acceleration-deviation stream (IMU): a hit is a threshold crossing,
 *    its velocity comes from the peak seen in a short window after the crossing;
 *  - a digital impact sensor: a hit is simply a trigger with no intensity.
 * Pure logic; the caller supplies the clock.
 */
#ifndef SC_HIT_H
#define SC_HIT_H

#include <stdbool.h>
#include <stdint.h>

#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t threshold;      /**< Deviation (e.g. mg from 1 g) that starts a hit; >= 1. */
    uint32_t peak_max;       /**< Deviation that maps to vel_max; > threshold. */
    uint32_t peak_window_ms; /**< How long the peak is tracked after the crossing; >= 1. */
    uint32_t refractory_ms;  /**< Dead time after a hit; >= 1. */
    uint8_t vel_min;         /**< 1..127. */
    uint8_t vel_max;         /**< vel_min..127. */
} sc_hit_config_t;

typedef struct {
    sc_hit_config_t cfg;
    bool tracking;
    bool have_hit;
    uint32_t peak;
    uint32_t start_ms;
    uint32_t last_hit_ms;
} sc_hit_t;

sc_hit_config_t sc_hit_default_config(void);

sc_err_t sc_hit_init(sc_hit_t *h, const sc_hit_config_t *cfg);

/**
 * Feed one deviation sample.
 *
 * @param velocity  Receives 1..127 when a hit fires.
 * @return true when a hit fires on this sample.
 */
bool sc_hit_update(sc_hit_t *h, uint32_t deviation, uint32_t now_ms, uint8_t *velocity);

/**
 * Digital trigger: fires unless inside the refractory period.
 *
 * @return true if the hit is accepted.
 */
bool sc_hit_trigger(sc_hit_t *h, uint32_t now_ms);

/** Map a deviation to velocity, linearly and saturated to [vel_min, vel_max]. */
uint8_t sc_hit_velocity(const sc_hit_config_t *cfg, uint32_t deviation);

#ifdef __cplusplus
}
#endif

#endif /* SC_HIT_H */
