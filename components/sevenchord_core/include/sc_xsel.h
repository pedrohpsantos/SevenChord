/*
 * Joystick X-axis selector: turns the raw 12-bit reading into -1 / 0 / +1 (left / centre /
 * right, or the reverse with `invert`). It is used to pick the accidental (flat / natural /
 * sharp) while the Y axis strums. Pure logic.
 *
 *  - From the centre, the axis must go past `threshold` codes from `center`.
 *  - It returns to the centre only when it is back inside `threshold - hysteresis`.
 *  - A new selection must be seen `confirm` samples in a row, so noise or the small X
 *    deviation of a Y strum does not change it.
 */
#ifndef SC_XSEL_H
#define SC_XSEL_H

#include <stdbool.h>
#include <stdint.h>

#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_XSEL_ADC_MAX 4095

typedef struct {
    uint16_t center;     /**< Raw value at rest. */
    uint16_t threshold;  /**< Distance from the centre that selects a side; >= 1. */
    uint16_t hysteresis; /**< Must be smaller than the threshold. */
    uint8_t confirm;     /**< Consecutive samples needed to change the selection; >= 1. */
    bool invert;         /**< Swap the two sides. */
} sc_xsel_config_t;

typedef struct {
    sc_xsel_config_t cfg;
    int8_t state;     /**< Current selection: -1, 0 or +1. */
    int8_t candidate; /**< Selection being confirmed. */
    uint8_t count;    /**< Consecutive samples that agreed with the candidate. */
} sc_xsel_t;

/** Both sides must be reachable: center >= threshold and center + threshold <= 4095. */
sc_err_t sc_xsel_config_validate(const sc_xsel_config_t *cfg);

sc_err_t sc_xsel_init(sc_xsel_t *x, const sc_xsel_config_t *cfg);

/**
 * Feed one reading (values above 4095 are clamped).
 *
 * @param[out] state  Receives the new selection when the function returns true.
 * @return true when the selection changed.
 */
bool sc_xsel_update(sc_xsel_t *x, uint16_t raw, int8_t *state);

/** Current selection; 0 for NULL. */
int8_t sc_xsel_state(const sc_xsel_t *x);

#ifdef __cplusplus
}
#endif

#endif /* SC_XSEL_H */
