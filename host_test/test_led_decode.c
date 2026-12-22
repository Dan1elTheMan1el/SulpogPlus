// Host test for the LED pattern classifier and the press decision.
#include "../main/led_decode.h"
#include "../main/settings.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

// Build an LED buffer from a list of {duration, r, g, b} patterns.
typedef struct {
    uint8_t d, r, g, b;
} pat_t;

static uint16_t build(uint8_t* buf, const pat_t* pats, int n) {
    buf[0] = 0;
    buf[1] = 0;
    buf[2] = 0;
    buf[3] = n & 0x1f;
    for (int i = 0; i < n; i++) {
        buf[4 + 3 * i] = pats[i].d;
        buf[4 + 3 * i + 1] = (uint8_t)((pats[i].g << 4) | pats[i].r);
        buf[4 + 3 * i + 2] = pats[i].b;
    }
    return 4 + 3 * n;
}

static led_event_t decode(const pat_t* pats, int n, int* ms, int* shakes) {
    uint8_t buf[128];
    uint16_t len = build(buf, pats, n);
    led_decoded_t d;
    assert(led_decode(buf, len, &d));
    if (ms) {
        *ms = d.pattern_ms;
    }
    if (shakes) {
        *shakes = d.ball_shakes;
    }
    return d.event;
}

static void test_events(void) {
    pat_t green[] = { { 5, 0, 8, 0 }, { 5, 0, 0, 0 }, { 5, 0, 8, 0 } };
    int ms = 0;
    assert(decode(green, 3, &ms, NULL) == LED_EVENT_POKEMON);
    assert(ms == (5 + 5 + 5) * 50);

    pat_t yellow[] = { { 5, 8, 8, 0 }, { 5, 0, 0, 0 } };
    assert(decode(yellow, 2, NULL, NULL) == LED_EVENT_NEW_POKEMON);

    pat_t blue[] = { { 5, 0, 0, 8 }, { 5, 0, 0, 0 } };
    assert(decode(blue, 2, NULL, NULL) == LED_EVENT_POKESTOP);

    pat_t bag[] = { { 5, 8, 8, 8 }, { 5, 8, 8, 8 } };  // solid white
    assert(decode(bag, 2, NULL, NULL) == LED_EVENT_BAG_FULL);

    pat_t box[] = { { 5, 8, 0, 0 }, { 5, 8, 0, 0 } };  // solid red, no off
    assert(decode(box, 2, NULL, NULL) == LED_EVENT_BOX_FULL);

    pat_t balls[] = { { 5, 8, 0, 0 }, { 5, 0, 0, 0 } };  // blinking red
    assert(decode(balls, 2, NULL, NULL) == LED_EVENT_BALLS_EMPTY);

    // catch: white shakes at the start, then green + blue
    pat_t caught[] = { { 3, 8, 8, 8 }, { 9, 0, 0, 0 }, { 3, 8, 8, 8 }, { 5, 0, 8, 0 }, { 5, 0, 0, 8 } };
    int shakes = 0;
    assert(decode(caught, 5, NULL, &shakes) == LED_EVENT_CAUGHT);
    assert(shakes == 2);

    // fled: white shakes then red
    pat_t fled[] = { { 3, 8, 8, 8 }, { 9, 0, 0, 0 }, { 5, 8, 0, 0 } };
    assert(decode(fled, 3, NULL, NULL) == LED_EVENT_FLED);

    // items: green/red/blue cycle, no off
    pat_t items[] = { { 2, 0, 8, 0 }, { 2, 8, 0, 0 }, { 2, 0, 0, 8 } };
    assert(decode(items, 3, NULL, NULL) == LED_EVENT_ITEMS);

    pat_t alloff[] = { { 5, 0, 0, 0 }, { 5, 0, 0, 0 } };
    assert(decode(alloff, 2, NULL, NULL) == LED_EVENT_NONE);

    printf("  events classified: ok\n");
}

static void test_malformed(void) {
    uint8_t buf[8] = { 0 };
    led_decoded_t d;
    assert(!led_decode(buf, 3, &d));   // too short
    buf[3] = 5;                        // claims 5 patterns but buffer is tiny
    assert(!led_decode(buf, 6, &d));
    printf("  malformed rejected: ok\n");
}

static void test_press_decision(void) {
    // all
    assert(led_should_press(LED_EVENT_POKEMON, CATCH_ALL));
    assert(led_should_press(LED_EVENT_NEW_POKEMON, CATCH_ALL));
    assert(led_should_press(LED_EVENT_POKESTOP, CATCH_ALL));
    // all but new: green yes, yellow no, stop yes
    assert(led_should_press(LED_EVENT_POKEMON, CATCH_ALL_BUT_NEW));
    assert(!led_should_press(LED_EVENT_NEW_POKEMON, CATCH_ALL_BUT_NEW));
    assert(led_should_press(LED_EVENT_POKESTOP, CATCH_ALL_BUT_NEW));
    // new only: green no, yellow yes
    assert(!led_should_press(LED_EVENT_POKEMON, CATCH_NEW_ONLY));
    assert(led_should_press(LED_EVENT_NEW_POKEMON, CATCH_NEW_ONLY));
    // off: nothing
    assert(!led_should_press(LED_EVENT_POKEMON, CATCH_OFF));
    assert(!led_should_press(LED_EVENT_POKESTOP, CATCH_OFF));
    // never press on results
    assert(!led_should_press(LED_EVENT_CAUGHT, CATCH_ALL));
    assert(!led_should_press(LED_EVENT_BAG_FULL, CATCH_ALL));
    printf("  press decision: ok\n");
}

int main(void) {
    printf("test_led_decode:\n");
    test_events();
    test_malformed();
    test_press_decision();
    printf("test_led_decode: all passed\n");
    return 0;
}
