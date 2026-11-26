#include "sc_debounce.h"

#include <stddef.h>

void sc_debounce_init(sc_debounce_t *d, bool initial_level, uint8_t threshold)
{
    if (d == NULL) {
        return;
    }
    d->stable = initial_level;
    d->candidate = initial_level;
    d->count = 0;
    d->threshold = (threshold < 1) ? 1 : threshold;
}

bool sc_debounce_update(sc_debounce_t *d, bool raw)
{
    if (d == NULL) {
        return false;
    }
    if (raw == d->stable) {
        /* Back to the stable level: any partial confirmation was just a bounce. */
        d->candidate = d->stable;
        d->count = 0;
        return false;
    }
    if (raw == d->candidate && d->count > 0) {
        d->count++;
    } else {
        d->candidate = raw;
        d->count = 1;
    }
    if (d->count >= d->threshold) {
        d->stable = raw;
        d->candidate = raw;
        d->count = 0;
        return true;
    }
    return false;
}

bool sc_debounce_idle(const sc_debounce_t *d)
{
    return d == NULL || d->count == 0;
}
