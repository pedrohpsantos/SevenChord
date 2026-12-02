#include "sc_xsel.h"

#include <stddef.h>

sc_err_t sc_xsel_config_validate(const sc_xsel_config_t *cfg)
{
    if (cfg == NULL || cfg->threshold < 1 || cfg->hysteresis >= cfg->threshold || cfg->confirm < 1) {
        return SC_ERR_INVALID_ARG;
    }
    if (cfg->center < cfg->threshold || (int)cfg->center + (int)cfg->threshold > SC_XSEL_ADC_MAX) {
        return SC_ERR_INVALID_ARG;
    }
    return SC_OK;
}

sc_err_t sc_xsel_init(sc_xsel_t *x, const sc_xsel_config_t *cfg)
{
    if (x == NULL || sc_xsel_config_validate(cfg) != SC_OK) {
        return SC_ERR_INVALID_ARG;
    }
    x->cfg = *cfg;
    x->state = 0;
    x->candidate = 0;
    x->count = 0;
    return SC_OK;
}

int8_t sc_xsel_state(const sc_xsel_t *x)
{
    return x == NULL ? (int8_t)0 : x->state;
}

/* Selection the reading points to, given the current state (the hysteresis only applies to
 * leaving a side). */
static int8_t target_for(const sc_xsel_t *x, int dev)
{
    const int thr = (int)x->cfg.threshold;
    const int release = thr - (int)x->cfg.hysteresis;
    if (dev >= thr) {
        return +1;
    }
    if (dev <= -thr) {
        return -1;
    }
    if (x->state == +1 && dev >= release) {
        return +1;
    }
    if (x->state == -1 && dev <= -release) {
        return -1;
    }
    return 0;
}

bool sc_xsel_update(sc_xsel_t *x, uint16_t raw, int8_t *state)
{
    if (x == NULL) {
        return false;
    }
    if (raw > SC_XSEL_ADC_MAX) {
        raw = SC_XSEL_ADC_MAX;
    }
    int dev = (int)raw - (int)x->cfg.center;
    if (x->cfg.invert) {
        dev = -dev;
    }
    const int8_t target = target_for(x, dev);
    if (target == x->state) {
        x->candidate = x->state;
        x->count = 0;
        return false;
    }
    if (target != x->candidate) {
        x->candidate = target;
        x->count = 0;
    }
    if (++x->count < x->cfg.confirm) {
        return false;
    }
    x->state = target;
    x->count = 0;
    if (state != NULL) {
        *state = x->state;
    }
    return true;
}
