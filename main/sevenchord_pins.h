/*
 * GPIO map for the ESP32 DevKit V1 (DOIT, 30 pins, USB-C), the board
 * confirmed by inspection and by reading the chip. The numbers come from the
 * "SevenChord > Pins" menu (idf.py menuconfig); the defaults are the proposal
 * of README 3.3.6 and have NOT been electrically validated yet.
 *
 * Pins 6-11 (flash), 1/3 (UART0) and the strapping pins 0, 2, 5, 12, 15 are
 * deliberately not used. GPIO34-39 are input-only and have no internal pull-up.
 */
#ifndef SEVENCHORD_PINS_H
#define SEVENCHORD_PINS_H

#include "sdkconfig.h"

/* Chord keys: C, D, E, F, G, A, B. Internal pull-up, active low. */
#define SC_PIN_KEY_C CONFIG_SEVENCHORD_PIN_KEY_C
#define SC_PIN_KEY_D CONFIG_SEVENCHORD_PIN_KEY_D
#define SC_PIN_KEY_E CONFIG_SEVENCHORD_PIN_KEY_E
#define SC_PIN_KEY_F CONFIG_SEVENCHORD_PIN_KEY_F
#define SC_PIN_KEY_G CONFIG_SEVENCHORD_PIN_KEY_G
#define SC_PIN_KEY_A CONFIG_SEVENCHORD_PIN_KEY_A
#define SC_PIN_KEY_B CONFIG_SEVENCHORD_PIN_KEY_B

/* Volume buttons and joystick button. Internal pull-up, active low. */
#define SC_PIN_VOL_DOWN CONFIG_SEVENCHORD_PIN_VOL_DOWN
#define SC_PIN_VOL_UP CONFIG_SEVENCHORD_PIN_VOL_UP
#define SC_PIN_JOY_BUTTON CONFIG_SEVENCHORD_PIN_JOY_BUTTON

/* Joystick axes on ADC1 (input-only pins). */
#define SC_PIN_JOY_X CONFIG_SEVENCHORD_PIN_JOY_X
#define SC_PIN_JOY_Y CONFIG_SEVENCHORD_PIN_JOY_Y

/* Optional components, not validated: impact sensor (VN/GPIO39, no pull-up) and IMU on I2C. */
#define SC_PIN_IMPACT CONFIG_SEVENCHORD_PIN_IMPACT
#define SC_PIN_I2C_SDA CONFIG_SEVENCHORD_PIN_I2C_SDA
#define SC_PIN_I2C_SCL CONFIG_SEVENCHORD_PIN_I2C_SCL

/* Passive buzzer driven by LEDC. */
#define SC_PIN_BUZZER CONFIG_SEVENCHORD_PIN_BUZZER

#endif /* SEVENCHORD_PINS_H */
