#include "led_decode.h"

#include "settings.h"

#include <string.h>

bool led_decode(const uint8_t* buffer, uint16_t len, led_decoded_t* out) {
    memset(out, 0, sizeof(*out));
    if (len < 4) {
        return false;
    }
    int count = buffer[3] & 0x1f;
    if (len < 4 + 3 * count) {
        return false;
    }

    int duration = 0, shakes = 0;
    int red = 0, green = 0, blue = 0, yellow = 0, white = 0, off = 0, notoff = 0;

    for (int i = 0; i < count; i++) {
        const uint8_t* pat = &buffer[4 + 3 * i];
        uint8_t d = pat[0];
        uint8_t r = pat[1] & 0xf;
        uint8_t g = (pat[1] >> 4) & 0xf;
        uint8_t b = pat[2] & 0xf;
        duration += d;

        if (!r && !g && !b) {
            off++;
            continue;
        }
        notoff++;
        // White blinks at the very start mark a catch animation (ball shaking).
        if (i <= 3 * 3 && r && g && b) {
            shakes++;
        }
        if (r && !g && !b) {
            red++;
        } else if (!r && g && !b) {
            green++;
        } else if (!r && !g && b) {
            blue++;
        } else if (r && g && !b) {
            yellow++;
        } else if (r && g && b) {
            white++;
        }
    }

    out->pattern_ms = duration * 50;
    out->ball_shakes = shakes;

    if (off && !notoff) {
        out->event = LED_EVENT_NONE;
    } else if (white && white == notoff) {
        out->event = LED_EVENT_BAG_FULL;
    } else if (red && off && red == notoff) {
        out->event = LED_EVENT_BALLS_EMPTY;
    } else if (red && !off && red == notoff) {
        out->event = LED_EVENT_BOX_FULL;
    } else if (green && green == notoff) {
        out->event = LED_EVENT_POKEMON;
    } else if (yellow && yellow == notoff) {
        out->event = LED_EVENT_NEW_POKEMON;
    } else if (blue && blue == notoff) {
        out->event = LED_EVENT_POKESTOP;
    } else if (shakes) {
        if (blue && green) {
            out->event = LED_EVENT_CAUGHT;
        } else if (red) {
            out->event = LED_EVENT_FLED;
        } else {
            out->event = LED_EVENT_UNKNOWN;
        }
    } else if (red && green && blue && !off) {
        out->event = LED_EVENT_ITEMS;
    } else {
        out->event = LED_EVENT_UNKNOWN;
    }
    return true;
}

bool led_should_press(led_event_t event, uint8_t catch_mode) {
    switch (event) {
    case LED_EVENT_POKEMON:  // green: registered species
        return catch_mode == CATCH_ALL || catch_mode == CATCH_ALL_BUT_NEW;
    case LED_EVENT_NEW_POKEMON:  // yellow: new species
        return catch_mode == CATCH_ALL || catch_mode == CATCH_NEW_ONLY;
    case LED_EVENT_POKESTOP:  // spin whenever catching at all
    case LED_EVENT_UNKNOWN:   // press on an unclassified pattern too, to be safe
        return catch_mode != CATCH_OFF;
    default:
        return false;
    }
}
