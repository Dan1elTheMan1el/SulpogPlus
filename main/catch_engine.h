#ifndef CATCH_ENGINE_H
#define CATCH_ENGINE_H

#include <stdint.h>

// Turns the game's LED writes into events and scheduled button presses.
// One game link at a time, so a single pending press is enough.

void catch_engine_init(void);

// Called from the Go Plus GATT handler when the game writes the LED characteristic.
void catch_engine_on_led(const uint8_t* buffer, uint16_t len);

// Cancel any pending press (call when the game link drops).
void catch_engine_on_unlink(void);

#endif /* CATCH_ENGINE_H */
