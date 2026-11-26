/*
 * Optional Hit gesture (both sources are off by default in Kconfig):
 *  - SEVENCHORD_HIT_IMPACT: a digital impact sensor on an input-only GPIO; the edge
 *    interrupt only notifies the task, the task applies the refractory period.
 *  - SEVENCHORD_HIT_MPU6050: an MPU-6050 on I2C (0x68) sampled at 250 Hz; the
 *    deviation of the acceleration magnitude from 1 g, peak over a short window,
 *    becomes the velocity.
 * A missing or non-answering part disables only that source: the probe failure is
 * logged and the rest of the firmware is unaffected. The register map was taken
 * from the MPU-6050 datasheet and is NOT validated on hardware.
 */
#ifndef SC_HIT_TASK_H
#define SC_HIT_TASK_H

#include "esp_err.h"

#ifdef __cplusplus
extern "C" {
#endif

/** Returns ESP_OK without doing anything when both sources are disabled. */
esp_err_t sc_hit_task_start(void);

#ifdef __cplusplus
}
#endif

#endif /* SC_HIT_TASK_H */
