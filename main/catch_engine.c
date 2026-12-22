#include "catch_engine.h"

#include "events.h"
#include "gatt_goplus.h"
#include "led_decode.h"
#include "log_tags.h"
#include "settings.h"

#include "esp_log.h"
#include "esp_random.h"
#include "esp_timer.h"

#include <string.h>

// A single pending press, fired by one esp_timer. If the game queues another LED pattern
// while a press is still pending we drop the newcomer — on one link the game paces its
// writes, so this only matters for back-to-back animations and losing one press is harmless.
static esp_timer_handle_t press_timer;
static volatile bool press_pending;

static void press_cb(void* arg) {
    (void)arg;
    press_pending = false;
    if (!gatt_goplus_is_linked()) {
        return;
    }

    // Button is sampled every 50 ms: byte layout per u/EeveesGalore's docs. Randomise the
    // press window (start sample 0-5, at least 4 samples long) so it doesn't look robotic.
    int start = esp_random() % 6;
    int last = start + 4 + (int)(esp_random() % (10 - start - 4));
    uint16_t pattern = 0;
    for (int i = 0; i < 10; i++) {
        pattern <<= 1;
        if (i >= start && i <= last) {
            pattern |= 1;
        }
    }
    pattern &= 0x03ff;
    uint8_t notify[2] = { (uint8_t)((pattern >> 8) & 0x03), (uint8_t)(pattern & 0xff) };
    ESP_LOGD(TAG_CATCH, "press (samples %d..%d)", start, last);
    gatt_goplus_send_button(notify);
}

void catch_engine_init(void) {
    const esp_timer_create_args_t args = {
        .callback = press_cb,
        .arg = NULL,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "catch_press",
    };
    ESP_ERROR_CHECK(esp_timer_create(&args, &press_timer));
    press_pending = false;
}

static void schedule_press(int pattern_ms) {
    if (press_pending) {
        return;
    }
    // Random human-like delay; skip if it would land after the LED pattern itself ends.
    int delay_ms = 1000 + (int)(esp_random() % 1501);
    if (delay_ms >= pattern_ms) {
        return;
    }
    press_pending = true;
    if (esp_timer_start_once(press_timer, (uint64_t)delay_ms * 1000) != ESP_OK) {
        press_pending = false;
        ESP_LOGW(TAG_CATCH, "could not arm press timer");
        return;
    }
    ESP_LOGD(TAG_CATCH, "press queued in %d ms", delay_ms);
}

void catch_engine_on_led(const uint8_t* buffer, uint16_t len) {
    led_decoded_t d;
    if (!led_decode(buffer, len, &d)) {
        ESP_LOGW(TAG_CATCH, "malformed LED write, len=%u", (unsigned)len);
        return;
    }

    uint8_t mode = settings_get().catch_mode;
    bool press = led_should_press(d.event, mode);

    switch (d.event) {
    case LED_EVENT_NONE:
        return;  // LEDs off: nothing to report
    case LED_EVENT_POKEMON:
        events_emit(EV_POKEMON, false);
        break;
    case LED_EVENT_NEW_POKEMON:
        // The one unsolicited screen wake: a new species we're configured to leave.
        events_emit(EV_NEW_POKEMON, !press);
        break;
    case LED_EVENT_POKESTOP:
        events_emit(EV_POKESTOP, false);
        break;
    case LED_EVENT_CAUGHT:
        events_emit(EV_CAUGHT, false);
        break;
    case LED_EVENT_FLED:
        events_emit(EV_FLED, false);
        break;
    case LED_EVENT_ITEMS:
        events_emit(EV_ITEMS, false);
        break;
    case LED_EVENT_BAG_FULL:
        events_emit(EV_BAG_FULL, false);
        break;
    case LED_EVENT_BOX_FULL:
        events_emit(EV_BOX_FULL, false);
        break;
    case LED_EVENT_BALLS_EMPTY:
        events_emit(EV_BALLS_EMPTY, false);
        break;
    case LED_EVENT_UNKNOWN:
    default:
        ESP_LOGD(TAG_CATCH, "unclassified LED pattern");
        break;
    }

    if (press) {
        schedule_press(d.pattern_ms);
    }
}

void catch_engine_on_unlink(void) {
    if (press_timer) {
        esp_timer_stop(press_timer);
    }
    press_pending = false;
}
