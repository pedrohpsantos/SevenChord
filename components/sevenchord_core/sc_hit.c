#include "sc_hit.h"

#include <string.h>

sc_hit_config_t sc_hit_default_config(void)
{
    const sc_hit_config_t cfg = {
        .threshold = 1500,
        .peak_max = 6000,
        .peak_window_ms = 8,
        .refractory_ms = 30,
        .vel_min = 30,
        .vel_max = 127,
    };
    return cfg;
}

static bool config_valid(const sc_hit_config_t *cfg)
{
    return cfg != NULL && cfg->threshold >= 1 && cfg->peak_max > cfg->threshold && cfg->peak_window_ms >= 1 &&
           cfg->refractory_ms >= 1 && cfg->vel_min >= 1 && cfg->vel_max <= 127 && cfg->vel_min <= cfg->vel_max;
}

sc_err_t sc_hit_init(sc_hit_t *h, const sc_hit_config_t *cfg)
{
    if (h == NULL || !config_valid(cfg)) {
        return SC_ERR_INVALID_ARG;
    }
    memset(h, 0, sizeof(*h));
    h->cfg = *cfg;
    return SC_OK;
}

uint8_t sc_hit_velocity(const sc_hit_config_t *cfg, uint32_t deviation)
{
    if (cfg == NULL) {
        return 1;
    }
    if (deviation <= cfg->threshold) {
        return cfg->vel_min;
    }
    if (deviation >= cfg->peak_max) {
        return cfg->vel_max;
    }
    const uint64_t span = (uint64_t)(cfg->peak_max - cfg->threshold);
    const uint64_t above = (uint64_t)(deviation - cfg->threshold);
    const uint64_t range = (uint64_t)(cfg->vel_max - cfg->vel_min);
    return (uint8_t)(cfg->vel_min + (above * range + span / 2) / span);
}

static bool in_refractory(const sc_hit_t *h, uint32_t now_ms)
{
    return h->have_hit && (uint32_t)(now_ms - h->last_hit_ms) < h->cfg.refractory_ms;
}

bool sc_hit_update(sc_hit_t *h, uint32_t deviation, uint32_t now_ms, uint8_t *velocity)
{
    if (h == NULL || velocity == NULL) {
        return false;
    }
    if (!h->tracking) {
        if (deviation >= h->cfg.threshold && !in_refractory(h, now_ms)) {
            h->tracking = true;
            h->peak = deviation;
            h->start_ms = now_ms;
        }
        return false;
    }
    if (deviation > h->peak) {
        h->peak = deviation;
    }
    if ((uint32_t)(now_ms - h->start_ms) >= h->cfg.peak_window_ms) {
        *velocity = sc_hit_velocity(&h->cfg, h->peak);
        h->tracking = false;
        h->have_hit = true;
        h->last_hit_ms = now_ms;
        return true;
    }
    return false;
}

bool sc_hit_trigger(sc_hit_t *h, uint32_t now_ms)
{
    if (h == NULL || in_refractory(h, now_ms)) {
        return false;
    }
    h->have_hit = true;
    h->last_hit_ms = now_ms;
    return true;
}
