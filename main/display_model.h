#ifndef DISPLAY_MODEL_H
#define DISPLAY_MODEL_H

#include <stdbool.h>
#include <stdint.h>

// Pure UI state machine: which page is shown, whether the screen is awake, and what a
// button press should make the rest of the firmware do. No hardware here — host-tested.
//
// Locked button map (see docs/ARCHITECTURE.md):
//   right short  -> wake if asleep, else cycle page
//   left short   -> select / toggle (toggles catch mode on the menu page)
//   left hold    -> arm OTA
//   right hold   -> unpair
// Screen is dark by default and wakes only on a press; the one exception is a skipped-new
// Pokemon, which flashes it (display_model_flash).

typedef enum {
    PAGE_STATUS = 0,  // link state, battery, session caught/spins/fled, session timer
    PAGE_TOTALS,      // lifetime totals
    PAGE_MENU,        // catch-mode toggle, OTA (left-hold), unpair (right-hold)
    PAGE_COUNT,
} ui_page_t;

typedef enum {
    ACT_RIGHT_SHORT = 0,
    ACT_LEFT_SHORT,
    ACT_LEFT_HOLD,
    ACT_RIGHT_HOLD,
} ui_action_t;

typedef enum {
    EFFECT_NONE = 0,
    EFFECT_REDRAW,        // visible state changed; repaint
    EFFECT_TOGGLE_CATCH,  // caller advances + persists catch mode
    EFFECT_ARM_OTA,
    EFFECT_UNPAIR,
} ui_effect_t;

// screen_timeout_s: how long the screen stays lit after any wake/press.
void display_model_init(uint8_t screen_timeout_s);

// Feed a button action at time now_ms. Returns the effect the caller must carry out.
ui_effect_t display_model_action(ui_action_t action, int64_t now_ms);

// Flash the screen for a skipped-new Pokemon: wakes and requests a brief highlight.
// Returns true if the caller should repaint.
bool display_model_flash(int64_t now_ms);

// Call periodically; turns the screen off once its wake has timed out.
// Returns true if the awake state changed (caller repaints / powers the panel).
bool display_model_tick(int64_t now_ms);

bool display_model_awake(void);
ui_page_t display_model_page(void);
bool display_model_flash_pending(void);  // true until the next repaint consumes it
void display_model_clear_flash(void);

#endif /* DISPLAY_MODEL_H */
