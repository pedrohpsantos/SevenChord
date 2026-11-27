#include "sc_hit_task.h"

#include "sdkconfig.h"

#if (CONFIG_SEVENCHORD_HIT_IMPACT || CONFIG_SEVENCHORD_HIT_MPU6050) && !CONFIG_SEVENCHORD_SIM_SCRIPTED_INPUT

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sc_app.h"
#include "sc_config.h"
#include "sc_debug.h"
#include "sc_hit.h"
#include "sevenchord_pins.h"

#if CONFIG_SEVENCHORD_HIT_IMPACT
#include "driver/gpio.h"
#endif
#if CONFIG_SEVENCHORD_HIT_MPU6050
#include "driver/i2c_master.h"
#endif

static const char *TAG = "sc_hit";

#define NOTIFY_IMPACT (1u << 0)
#define SAMPLE_PERIOD_MS 4 /* 250 Hz */
#define MAX_CONSECUTIVE_READ_ERRORS 50
#define LOG_MASK 0x3F

#if CONFIG_SEVENCHORD_HIT_MPU6050
#define MPU_ADDR 0x68
#define MPU_REG_PWR_MGMT_1 0x6B
#define MPU_REG_ACCEL_CONFIG 0x1C
#define MPU_REG_ACCEL_XOUT_H 0x3B
#define MPU_REG_WHO_AM_I 0x75
#define MPU_WHO_AM_I_VALUE 0x68
#define MPU_ACCEL_FS_8G 0x10 /* AFS_SEL = 2 -> +-8 g */
#define MPU_LSB_PER_G 4096.0f
#define I2C_TIMEOUT_MS 20
#define I2C_SPEED_HZ 400000
#define HIT_THRESHOLD_MG CONFIG_SEVENCHORD_HIT_THRESHOLD_MG
#define HIT_PEAK_MAX_MG CONFIG_SEVENCHORD_HIT_PEAK_MAX_MG
#else
#define HIT_THRESHOLD_MG 1500
#define HIT_PEAK_MAX_MG 6000
#endif

static TaskHandle_t s_task;
static sc_hit_t s_hit;
static uint32_t s_dropped;

#if CONFIG_SEVENCHORD_HIT_MPU6050
static i2c_master_bus_handle_t s_bus;
static i2c_master_dev_handle_t s_imu;
static bool s_imu_ok;
static unsigned s_read_errors;
#endif

#if CONFIG_SEVENCHORD_HIT_IMPACT
/* Interrupt: notify only. */
static void IRAM_ATTR impact_isr(void *arg)
{
    (void)arg;
    BaseType_t woken = pdFALSE;
    xTaskNotifyFromISR(s_task, NOTIFY_IMPACT, eSetBits, &woken);
    if (woken == pdTRUE) {
        portYIELD_FROM_ISR(woken);
    }
}
#endif

static void publish_hit(uint8_t velocity, uint32_t now)
{
    sc_dbg_latency_rise();
    const gesture_event_t g = {
        .type = SC_GESTURE_HIT, .string = 0, .velocity = velocity, .ms = now, .t_us = sc_now_us()};
    if (xQueueSend(g_q_gesture, &g, 0) != pdTRUE) {
        s_dropped++;
        if ((s_dropped & LOG_MASK) == 1) {
            ESP_LOGW(TAG, "gesture queue full, %u hit(s) dropped", (unsigned)s_dropped);
        }
    }
}

#if CONFIG_SEVENCHORD_HIT_MPU6050

static esp_err_t imu_write(uint8_t reg, uint8_t value)
{
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(s_imu, buf, sizeof(buf), I2C_TIMEOUT_MS);
}

static esp_err_t imu_read(uint8_t reg, uint8_t *data, size_t len)
{
    return i2c_master_transmit_receive(s_imu, &reg, 1, data, len, I2C_TIMEOUT_MS);
}

static esp_err_t imu_init(void)
{
    const i2c_master_bus_config_t bus_cfg = {
        .i2c_port = I2C_NUM_0,
        .sda_io_num = SC_PIN_I2C_SDA,
        .scl_io_num = SC_PIN_I2C_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    esp_err_t err = i2c_new_master_bus(&bus_cfg, &s_bus);
    if (err != ESP_OK) {
        return err;
    }
    err = i2c_master_probe(s_bus, MPU_ADDR, I2C_TIMEOUT_MS);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "no device answers at I2C address 0x%02x (is the MPU-6050 connected?)", MPU_ADDR);
        goto fail;
    }
    const i2c_device_config_t dev_cfg = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = MPU_ADDR,
        .scl_speed_hz = I2C_SPEED_HZ,
    };
    err = i2c_master_bus_add_device(s_bus, &dev_cfg, &s_imu);
    if (err != ESP_OK) {
        goto fail;
    }

    uint8_t who = 0;
    err = imu_read(MPU_REG_WHO_AM_I, &who, 1);
    if (err != ESP_OK) {
        goto fail_dev;
    }
    if (who != MPU_WHO_AM_I_VALUE) {
        ESP_LOGW(TAG, "unexpected WHO_AM_I 0x%02x (expected 0x%02x): not an MPU-6050, IMU disabled", who,
                 MPU_WHO_AM_I_VALUE);
        err = ESP_ERR_NOT_SUPPORTED;
        goto fail_dev;
    }
    err = imu_write(MPU_REG_PWR_MGMT_1, 0x00); /* leave sleep mode, internal 8 MHz oscillator */
    if (err == ESP_OK) {
        err = imu_write(MPU_REG_ACCEL_CONFIG, MPU_ACCEL_FS_8G);
    }
    if (err != ESP_OK) {
        goto fail_dev;
    }
    return ESP_OK;

fail_dev:
    (void)i2c_master_bus_rm_device(s_imu);
fail:
    (void)i2c_del_master_bus(s_bus);
    return err;
}

/* Deviation of the acceleration magnitude from 1 g, in mg; false on an I2C error. */
static bool imu_deviation_mg(uint32_t *deviation)
{
    uint8_t raw[6];
    if (imu_read(MPU_REG_ACCEL_XOUT_H, raw, sizeof(raw)) != ESP_OK) {
        return false;
    }
    const int16_t ax = (int16_t)((raw[0] << 8) | raw[1]);
    const int16_t ay = (int16_t)((raw[2] << 8) | raw[3]);
    const int16_t az = (int16_t)((raw[4] << 8) | raw[5]);
    const float g = sqrtf((float)ax * (float)ax + (float)ay * (float)ay + (float)az * (float)az) / MPU_LSB_PER_G;
    *deviation = (uint32_t)fabsf((g - 1.0f) * 1000.0f);
    return true;
}

#endif /* CONFIG_SEVENCHORD_HIT_MPU6050 */

static void hit_task(void *arg)
{
    (void)arg;
    for (;;) {
        uint32_t bits = 0;
#if CONFIG_SEVENCHORD_HIT_MPU6050
        const TickType_t wait = s_imu_ok ? pdMS_TO_TICKS(SAMPLE_PERIOD_MS) : portMAX_DELAY;
#else
        const TickType_t wait = portMAX_DELAY;
#endif
        xTaskNotifyWait(0, UINT32_MAX, &bits, wait);
        const uint32_t now = sc_now_ms();

#if CONFIG_SEVENCHORD_HIT_IMPACT
        if ((bits & NOTIFY_IMPACT) != 0 && sc_hit_trigger(&s_hit, now)) {
            publish_hit(CONFIG_SEVENCHORD_HIT_DEFAULT_VELOCITY, now);
        }
#endif
#if CONFIG_SEVENCHORD_HIT_MPU6050
        if (s_imu_ok) {
            uint32_t deviation = 0;
            if (imu_deviation_mg(&deviation)) {
                s_read_errors = 0;
                uint8_t velocity = 0;
                if (sc_hit_update(&s_hit, deviation, now, &velocity)) {
                    publish_hit(velocity, now);
                }
            } else if (++s_read_errors >= MAX_CONSECUTIVE_READ_ERRORS) {
                ESP_LOGE(TAG, "IMU stopped answering, MPU-6050 hits disabled");
                s_imu_ok = false;
            }
        }
#endif
    }
}

esp_err_t sc_hit_task_start(void)
{
    const sc_hit_config_t cfg = {
        .threshold = HIT_THRESHOLD_MG,
        .peak_max = HIT_PEAK_MAX_MG,
        .peak_window_ms = 8,
        .refractory_ms = CONFIG_SEVENCHORD_HIT_REFRACTORY_MS,
        .vel_min = 30,
        .vel_max = 127,
    };
    if (sc_hit_init(&s_hit, &cfg) != SC_OK) {
        ESP_LOGE(TAG, "invalid hit configuration (threshold must be below the maximum-velocity peak)");
        return ESP_ERR_INVALID_ARG;
    }

    bool any_source = false;

#if CONFIG_SEVENCHORD_HIT_MPU6050
    const esp_err_t imu_err = imu_init();
    if (imu_err == ESP_OK) {
        s_imu_ok = true;
        any_source = true;
        ESP_LOGI(TAG, "MPU-6050 ready (+-8 g, 250 Hz)");
    } else {
        ESP_LOGE(TAG, "MPU-6050 disabled: %s", esp_err_to_name(imu_err));
    }
#endif

#if CONFIG_SEVENCHORD_HIT_IMPACT
    const gpio_config_t io = {
        .pin_bit_mask = 1ULL << SC_PIN_IMPACT,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE, /* GPIO39 has no internal pull-up */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
#if CONFIG_SEVENCHORD_HIT_IMPACT_ACTIVE_LOW
        .intr_type = GPIO_INTR_NEGEDGE,
#else
        .intr_type = GPIO_INTR_POSEDGE,
#endif
    };
    esp_err_t io_err = gpio_config(&io);
    if (io_err != ESP_OK) {
        ESP_LOGE(TAG, "impact sensor pin: %s", esp_err_to_name(io_err));
    } else {
        any_source = true;
    }
#endif

    if (!any_source) {
        ESP_LOGW(TAG, "no hit source available, the Hit gesture is off");
        return ESP_ERR_NOT_FOUND;
    }
    if (xTaskCreatePinnedToCore(hit_task, "hit", SC_STACK_HIT, NULL, SC_PRIO_HIT, &s_task, SC_CORE_SENSORS) != pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    sc_app_register_task(s_task, "hit");

#if CONFIG_SEVENCHORD_HIT_IMPACT
    esp_err_t isr_err = gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    if (isr_err != ESP_OK && isr_err != ESP_ERR_INVALID_STATE) { /* INVALID_STATE: already installed */
        return isr_err;
    }
    isr_err = gpio_isr_handler_add((gpio_num_t)SC_PIN_IMPACT, impact_isr, NULL);
    if (isr_err != ESP_OK) {
        return isr_err;
    }
#endif
    return ESP_OK;
}

#else /* both sources disabled, or the simulation profile */

esp_err_t sc_hit_task_start(void)
{
    return ESP_OK;
}

#endif
