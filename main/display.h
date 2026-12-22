#ifndef DISPLAY_H
#define DISPLAY_H

#include "display_model.h"

#include <stdbool.h>

// Owns the ST7789 panel and the UI state machine. Starts dark.
void display_init(void);

// Called by the input task with a decoded button action. Applies the UI effect
// (page change, catch-mode toggle, OTA arm, unpair) and repaints.
void ui_on_action(ui_action_t action);

bool display_awake(void);

// Turn the panel/backlight off (used before deep sleep).
void display_power_off(void);

#endif /* DISPLAY_H */
