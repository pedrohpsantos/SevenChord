/*
 * Task layout and queue sizes. Every number here is an INITIAL value taken
 * from README 3.3.2 or chosen conservatively; none of them has been measured
 * on the bench. Validate priorities, stack sizes and queue depths with the
 * procedure in docs/engineering/bench-validation.md before trusting them.
 */
#ifndef SC_CONFIG_H
#define SC_CONFIG_H

/* Queue depths (README 3.3.2). */
#define SC_Q_BUTTON_LEN 16
#define SC_Q_GESTURE_LEN 32
#define SC_Q_LINK_LEN 4
#define SC_Q_JINGLE_LEN 4

/* Priorities (higher = more urgent). Sensor tasks outrank the engine so that
 * input is never delayed by MIDI work. */
#define SC_PRIO_STRUM 6
#define SC_PRIO_AUDIO 5
#define SC_PRIO_BUTTONS 5
#define SC_PRIO_HIT 5
#define SC_PRIO_ENGINE 4
#define SC_PRIO_MIDI_TX 4
#define SC_PRIO_FEEDBACK 2
#define SC_PRIO_LIVE_VIEW 1

/* Sensor tasks are pinned to core 1; the BLE host stays where Kconfig puts it
 * (core 0 by default). Engine and transmit tasks are free to run on either core. */
#define SC_CORE_SENSORS 1

/* Stack sizes in bytes. */
#define SC_STACK_STRUM 4096
#define SC_STACK_AUDIO 4096
#define SC_STACK_BUTTONS 3072
#define SC_STACK_HIT 4096
#define SC_STACK_ENGINE 4096
#define SC_STACK_MIDI_TX 4096
#define SC_STACK_FEEDBACK 3072
#define SC_STACK_LIVE_VIEW 4096
#define SC_STACK_SIM 4096

#endif /* SC_CONFIG_H */
