// Harness stand-in for the board's pins.h, which the real watch.h includes.
// It has the button reads faces and movement make; harness_hw.c returns the
// state harness_button_down/up set. Any other pin a face touches is
// undeclared, so that face doesn't compile until the harness supports it.
#pragma once

#include <stdbool.h>

bool HAL_GPIO_BTN_LIGHT_read(void);
bool HAL_GPIO_BTN_MODE_read(void);
bool HAL_GPIO_BTN_ALARM_read(void);

// The pin numbers gossamer's HAL_GPIO_PIN macro gives on sensorwatch_red
// (gossamer/boards/sensorwatch_red/pins.h). wareki_face tests these as
// booleans, which is always true on the watch too.
static inline unsigned HAL_GPIO_BTN_LIGHT_pin(void) { return 22; }
static inline unsigned HAL_GPIO_BTN_MODE_pin(void) { return 23; }
static inline unsigned HAL_GPIO_BTN_ALARM_pin(void) { return 2; }

// The accelerometer's interrupt line (activity_logging_face): low, as for a
// watch lying still.
bool HAL_GPIO_A4_read(void);
