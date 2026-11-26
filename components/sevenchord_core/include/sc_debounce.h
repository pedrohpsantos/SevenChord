/*
 * Button debounce on 1 ms samples: the raw level must differ from the stable
 * level for `threshold` consecutive samples before the stable level changes.
 * Pure logic, one instance per button.
 */
#ifndef SC_DEBOUNCE_H
#define SC_DEBOUNCE_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    bool stable;     /**< Debounced level. */
    bool candidate;  /**< Level currently being confirmed. */
    uint8_t count;   /**< Consecutive samples equal to candidate while it differs from stable. */
    uint8_t threshold;
} sc_debounce_t;

/** @p threshold below 1 is treated as 1. */
void sc_debounce_init(sc_debounce_t *d, bool initial_level, uint8_t threshold);

/**
 * Feed one raw sample.
 *
 * @return true when the stable level changed on this sample (read d->stable).
 */
bool sc_debounce_update(sc_debounce_t *d, bool raw);

/** True when nothing is being confirmed: the raw level equals the stable one. */
bool sc_debounce_idle(const sc_debounce_t *d);

#ifdef __cplusplus
}
#endif

#endif /* SC_DEBOUNCE_H */
