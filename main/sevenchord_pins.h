/*
 * GPIO map for the ESP32 DevKit V1 (DOIT, 30 pins, USB-C), the board
 * confirmed by visual inspection. This is a project proposal (README 3.3.6)
 * and has NOT been electrically validated yet; every pin below exists on the
 * 30-pin header. Pins 6-11 (flash), 1/3 (UART0) and the strapping pins
 * 0, 2, 5, 12, 15 are deliberately not used. GPIO34-39 are input-only and
 * have no internal pull-up.
 */
#ifndef SEVENCHORD_PINS_H
#define SEVENCHORD_PINS_H

/* Chord keys: C, D, E, F, G, A, B. Internal pull-up, active low. */
#define SC_PIN_KEY_C 13
#define SC_PIN_KEY_D 14
#define SC_PIN_KEY_E 4
#define SC_PIN_KEY_F 16
#define SC_PIN_KEY_G 17
#define SC_PIN_KEY_A 18
#define SC_PIN_KEY_B 19

/* Volume buttons and joystick button. Internal pull-up, active low. */
#define SC_PIN_VOL_DOWN 23
#define SC_PIN_VOL_UP 27
#define SC_PIN_JOY_BUTTON 25

/* Joystick axes on ADC1 (input-only pins). */
#define SC_PIN_JOY_X 34
#define SC_PIN_JOY_Y 35

/* Optional components, not validated: impact sensor (VP/GPIO39, no pull-up). */
#define SC_PIN_IMPACT 39

/* Optional IMU on I2C. */
#define SC_PIN_I2C_SDA 21
#define SC_PIN_I2C_SCL 22

/* Passive buzzer driven by LEDC. */
#define SC_PIN_BUZZER 26

#endif /* SEVENCHORD_PINS_H */
