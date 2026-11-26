#include "sc_strum.h"

#include <math.h>
#include <stdlib.h>

#define Y_SCALE_SHIFT 4

sc_strum_config_t sc_strum_default_config(void)
{
    const sc_strum_config_t cfg = {
        .center = 2048,
        .dead_zone = 300,
        .hysteresis = 60,
        .iir_shift = 1,
        .speed_min = 1.0f,
        .speed_max = 20.0f,
        .vel_min = 20,
        .vel_max = 127,
    };
    return cfg;
}

static int zone_width(const sc_strum_config_t *cfg, int side)
{
    const int span = (side > 0) ? (SC_STRUM_ADC_MAX - (int)cfg->center - (int)cfg->dead_zone)
                                : ((int)cfg->center - (int)cfg->dead_zone);
    return span / SC_STRUM_ZONES;
}

sc_err_t sc_strum_config_validate(const sc_strum_config_t *cfg)
{
    if (cfg == NULL) {
        return SC_ERR_INVALID_ARG;
    }
    if (cfg->iir_shift > SC_STRUM_MAX_IIR_SHIFT) {
        return SC_ERR_INVALID_ARG;
    }
    if (cfg->vel_min < 1 || cfg->vel_max > 127 || cfg->vel_min > cfg->vel_max) {
        return SC_ERR_INVALID_ARG;
    }
    if (!(cfg->speed_min >= 0.0f) || !(cfg->speed_max > cfg->speed_min)) {
        return SC_ERR_INVALID_ARG;
    }
    if (cfg->center > SC_STRUM_ADC_MAX || cfg->hysteresis > cfg->dead_zone) {
        return SC_ERR_INVALID_ARG;
    }
    /* Both sides need six non-empty zones, and hysteresis must fit inside one zone. */
    const int w_down = zone_width(cfg, +1);
    const int w_up = zone_width(cfg, -1);
    const int w_min = w_down < w_up ? w_down : w_up;
    if (w_min < 1 || (int)cfg->hysteresis > w_min) {
        return SC_ERR_INVALID_ARG;
    }
    return SC_OK;
}

sc_err_t sc_strum_init(sc_strum_t *st, const sc_strum_config_t *cfg)
{
    if (st == NULL || sc_strum_config_validate(cfg) != SC_OK) {
        return SC_ERR_INVALID_ARG;
    }
    st->cfg = *cfg;
    st->y16 = (int32_t)cfg->center << Y_SCALE_SHIFT;
    st->speed = 0.0f;
    st->last_ms = 0;
    st->zone = -1;
    st->side = 0;
    st->primed = 0;
    return SC_OK;
}

uint8_t sc_strum_velocity(const sc_strum_config_t *cfg, float speed_codes_per_ms)
{
    if (cfg == NULL) {
        return 1;
    }
    if (!(speed_codes_per_ms > cfg->speed_min)) {
        return cfg->vel_min;
    }
    if (speed_codes_per_ms >= cfg->speed_max) {
        return cfg->vel_max;
    }
    const float t = (speed_codes_per_ms - cfg->speed_min) / (cfg->speed_max - cfg->speed_min);
    const float v = (float)cfg->vel_min + t * (float)(cfg->vel_max - cfg->vel_min);
    int iv = (int)(v + 0.5f);
    if (iv < cfg->vel_min) {
        iv = cfg->vel_min;
    }
    if (iv > cfg->vel_max) {
        iv = cfg->vel_max;
    }
    return (uint8_t)iv;
}

uint16_t sc_strum_filtered(const sc_strum_t *st)
{
    if (st == NULL) {
        return 0;
    }
    return (uint16_t)(st->y16 >> Y_SCALE_SHIFT);
}

/* Zone of a magnitude without hysteresis; used only to seed the state at start-up. */
static int plain_zone(const sc_strum_config_t *cfg, int side, int mag)
{
    if (mag < (int)cfg->dead_zone) {
        return -1;
    }
    const int z = (mag - (int)cfg->dead_zone) / zone_width(cfg, side);
    return z > SC_STRUM_ZONES - 1 ? SC_STRUM_ZONES - 1 : z;
}

static void emit(int side, int zone, uint8_t velocity, sc_strum_event_t *ev)
{
    if (side > 0) {
        ev->dir = SC_STRUM_DOWN;
        ev->string = (uint8_t)zone;
    } else {
        ev->dir = SC_STRUM_UP;
        ev->string = (uint8_t)(SC_STRUM_ZONES - 1 - zone);
    }
    ev->velocity = velocity;
}

size_t sc_strum_update(sc_strum_t *st, uint16_t raw, uint32_t now_ms,
                       sc_strum_event_t out[SC_STRUM_MAX_EVENTS])
{
    if (st == NULL || out == NULL) {
        return 0;
    }
    if (raw > SC_STRUM_ADC_MAX) {
        raw = SC_STRUM_ADC_MAX;
    }
    const sc_strum_config_t *cfg = &st->cfg;

    if (!st->primed) {
        st->y16 = (int32_t)raw << Y_SCALE_SHIFT;
        st->last_ms = now_ms;
        st->primed = 1;
        const int dev0 = (int)raw - (int)cfg->center;
        st->side = (int8_t)((dev0 > 0) - (dev0 < 0));
        st->zone = (int8_t)(st->side == 0 ? -1 : plain_zone(cfg, st->side, abs(dev0)));
        if (st->zone < 0) {
            st->side = 0;
        }
        return 0;
    }

    uint32_t dt = now_ms - st->last_ms; /* unsigned: wrap-safe */
    st->last_ms = now_ms;
    if (dt == 0) {
        dt = 1;
    }

    const int prev_y = (int)(st->y16 >> Y_SCALE_SHIFT);
    const int32_t diff = ((int32_t)raw << Y_SCALE_SHIFT) - st->y16;
    st->y16 += diff / (1 << cfg->iir_shift);
    const int y = (int)(st->y16 >> Y_SCALE_SHIFT);

    const float inst = fabsf((float)(y - prev_y)) / (float)dt;
    st->speed = 0.5f * st->speed + 0.5f * inst;

    const int dev = y - (int)cfg->center;
    const int mag = abs(dev);
    const int sgn = (dev > 0) - (dev < 0);

    /* A single sample that crosses the whole dead zone to the other side re-arms. */
    if (st->zone >= 0 && sgn != 0 && sgn != st->side) {
        st->zone = -1;
        st->side = 0;
    }

    const int side = (st->zone >= 0) ? st->side : sgn;
    if (side == 0) {
        return 0;
    }
    const int w = zone_width(cfg, side);
    const int d = (int)cfg->dead_zone;
    const int h = (int)cfg->hysteresis;
    size_t n = 0;

    /* Outward: commit each boundary k when the magnitude passes D + k*W + H. */
    while (st->zone + 1 < SC_STRUM_ZONES && mag >= d + (st->zone + 1) * w + h) {
        st->zone++;
        st->side = (int8_t)side;
        emit(side, st->zone, sc_strum_velocity(cfg, st->speed), &out[n++]);
    }
    /* Inward: leave zone k when the magnitude drops below D + k*W - H; never fires. */
    while (st->zone >= 0 && mag < d + st->zone * w - h) {
        st->zone--;
    }
    if (st->zone < 0) {
        st->side = 0;
    }
    return n;
}
