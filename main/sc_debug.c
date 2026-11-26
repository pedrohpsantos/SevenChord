#include "sc_debug.h"

#if CONFIG_SEVENCHORD_DEBUG_LATENCY_PIN && !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

#include "driver/gpio.h"

#define LATENCY_GPIO CONFIG_SEVENCHORD_PIN_LATENCY

esp_err_t sc_dbg_latency_init(void)
{
    const gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << LATENCY_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    esp_err_t err = gpio_config(&cfg);
    if (err == ESP_OK) {
        err = gpio_set_level(LATENCY_GPIO, 0);
    }
    return err;
}

void sc_dbg_latency_rise(void)
{
    (void)gpio_set_level(LATENCY_GPIO, 1);
}

void sc_dbg_latency_fall(void)
{
    (void)gpio_set_level(LATENCY_GPIO, 0);
}

#endif
