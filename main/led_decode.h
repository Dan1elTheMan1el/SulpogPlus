#ifndef LED_DECODE_H
#define LED_DECODE_H

#include <stdbool.h>
#include <stdint.h>

// Classifies the LED pattern the game writes to the LED characteristic into an event.
// Pure logic, host-tested; ported from pgpemu's pgp_led_handler.c colour counting.
//
// Buffer layout: [b0][b1][b2][count|priority<<5] then `count` patterns of 3 bytes each:
//   [duration (x50ms)][green<<4 | red][flags<<4 | blue]

typedef enum {
    LED_EVENT_NONE = 0,  // all patterns off
    LED_EVENT_POKEMON,   // blinking green — a registered species in range
    LED_EVENT_NEW_POKEMON,  // blinking yellow — an un-registered species in range
    LED_EVENT_POKESTOP,  // blinking blue — a stop in range
    LED_EVENT_CAUGHT,    // ball shake then green+blue
    LED_EVENT_FLED,      // ball shake then red
    LED_EVENT_ITEMS,     // green/red/blue cycle — got items from a stop
    LED_EVENT_BAG_FULL,  // solid white
    LED_EVENT_BOX_FULL,  // solid red
    LED_EVENT_BALLS_EMPTY,  // blinking red — out of balls / stop out of range
    LED_EVENT_UNKNOWN,   // a pattern we can't classify
} led_event_t;

typedef struct {
    led_event_t event;
    int pattern_ms;   // total pattern duration, for bounding the press delay
    int ball_shakes;  // white blinks seen at the start of a catch animation
} led_decoded_t;

// Returns false if the buffer is malformed (too short or truncated).
bool led_decode(const uint8_t* buffer, uint16_t len, led_decoded_t* out);

// Whether the device should press its button for this event under the given catch mode
// (catch_mode_t from settings.h).
bool led_should_press(led_event_t event, uint8_t catch_mode);

#endif /* LED_DECODE_H */
