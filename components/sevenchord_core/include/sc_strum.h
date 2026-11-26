/*
 * Joystick strum detection: a pure state machine fed with raw 12-bit ADC
 * samples of the vertical axis. A positive deflection (raw above center) is a
 * "down" stroke and fires strings 0..5 (low to high) as each of six zones is
 * crossed outwards; a negative deflection is an "up" stroke and fires strings
 * 5..0. Moving back towards the center never fires; entering the dead zone
 * re-arms the gesture. Hysteresis keeps noise from re-triggering a boundary.
 */
#ifndef SC_STRUM_H
#define SC_STRUM_H

#include <stddef.h>
#include <stdint.h>

#include "sevenchord_core.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SC_STRUM_ZONES 6
#define SC_STRUM_MAX_EVENTS SC_STRUM_ZONES
#define SC_STRUM_ADC_MAX 4095
#define SC_STRUM_MAX_IIR_SHIFT 6

typedef enum {
    SC_STRUM_DOWN = 0,
    SC_STRUM_UP = 1
} sc_strum_dir_t;

/** Calibration parameters. All distances are in raw ADC codes. */
typedef struct {
    uint16_t center;     /**< Raw code at rest. */
    uint16_t dead_zone;  /**< Half width of the central dead zone. */
    uint16_t hysteresis; /**< Extra distance to commit a boundary; <= dead_zone and <= zone width. */
    uint8_t iir_shift;   /**< Low-pass filter: y += (x - y) / 2^shift; 0 disables it. */
    float speed_min;     /**< Crossing speed (codes/ms) that maps to vel_min. */
    float speed_max;     /**< Crossing speed (codes/ms) that maps to vel_max; > speed_min. */
    uint8_t vel_min;     /**< 1..127. */
    uint8_t vel_max;     /**< vel_min..127. */
} sc_strum_config_t;

/** One fired string. */
typedef struct {
    uint8_t string;        /**< 0..SC_CHORD_STRING_COUNT-1. */
    sc_strum_dir_t dir;
    uint8_t velocity;      /**< 1..127. */
} sc_strum_event_t;

typedef struct {
    sc_strum_config_t cfg;
    int32_t y16;     /**< Filtered value, scaled by 16. */
    float speed;     /**< Smoothed speed in codes/ms. */
    uint32_t last_ms;
    int8_t zone;     /**< -1 = dead zone, 0..5 = committed zone. */
    int8_t side;     /**< +1 = down (raw above center), -1 = up, 0 = none. */
    uint8_t primed;
} sc_strum_t;

/** Initial calibration; bench values to be tuned, not measurements. */
sc_strum_config_t sc_strum_default_config(void);

/** Check that a configuration is usable (ranges, zones fit inside the ADC range). */
sc_err_t sc_strum_config_validate(const sc_strum_config_t *cfg);

/** Initialise a detector. Returns SC_ERR_INVALID_ARG on NULL or an invalid config. */
sc_err_t sc_strum_init(sc_strum_t *st, const sc_strum_config_t *cfg);

/**
 * Feed one sample.
 *
 * @param raw     Raw ADC code; values above 4095 are clamped.
 * @param now_ms  Monotonic millisecond clock (wrap-safe).
 * @param out     Receives up to SC_STRUM_MAX_EVENTS events in firing order.
 * @return Number of events written to @p out.
 */
size_t sc_strum_update(sc_strum_t *st, uint16_t raw, uint32_t now_ms,
                       sc_strum_event_t out[SC_STRUM_MAX_EVENTS]);

/** Map a crossing speed to MIDI velocity, linearly and saturated to [vel_min, vel_max]. */
uint8_t sc_strum_velocity(const sc_strum_config_t *cfg, float speed_codes_per_ms);

/** Current filtered raw value (for diagnostics). */
uint16_t sc_strum_filtered(const sc_strum_t *st);

#ifdef __cplusplus
}
#endif

#endif /* SC_STRUM_H */
