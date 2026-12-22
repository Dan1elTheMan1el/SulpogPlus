#include "input.h"

#include "board_pins.h"
#include "display.h"
#include "log_tags.h"

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define POLL_MS       20
#define SHORT_MIN_MS  40     // shorter than this is a bounce
#define LEFT_HOLD_MS  3000   // left hold -> arm OTA
#define RIGHT_HOLD_MS 5000   // right hold -> unpair

typedef struct {
    gpio_num_t pin;
    bool is_left;
    int hold_ms;
    bool down;
    int64_t down_at;
    bool hold_fired;
} button_t;

static button_t btns[2];

static void dispatch(const button_t* b, bool is_hold) {
    if (is_hold) {
        ui_on_action(b->is_left ? ACT_LEFT_HOLD : ACT_RIGHT_HOLD);
    } else {
        ui_on_action(b->is_left ? ACT_LEFT_SHORT : ACT_RIGHT_SHORT);
    }
}

static void poll_button(button_t* b) {
    bool pressed = (gpio_get_level(b->pin) == 0);  // active-low
    int64_t now = esp_timer_get_time() / 1000;

    if (pressed && !b->down) {
        b->down = true;
        b->down_at = now;
        b->hold_fired = false;
    } else if (pressed && b->down) {
        if (!b->hold_fired && (now - b->down_at) >= b->hold_ms) {
            b->hold_fired = true;
            dispatch(b, true);  // fire hold the moment it's reached, while still held
        }
    } else if (!pressed && b->down) {
        int64_t dur = now - b->down_at;
        b->down = false;
        if (!b->hold_fired && dur >= SHORT_MIN_MS) {
            dispatch(b, false);
        }
    }
}

static void input_task(void* arg) {
    (void)arg;
    for (;;) {
        poll_button(&btns[0]);
        poll_button(&btns[1]);
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
    }
}

void input_init(void) {
    btns[0] = (button_t){ .pin = PIN_BTN_RIGHT, .is_left = false, .hold_ms = RIGHT_HOLD_MS };
    btns[1] = (button_t){ .pin = PIN_BTN_LEFT, .is_left = true, .hold_ms = LEFT_HOLD_MS };

    // GPIO0 can use the internal pull-up; GPIO35 is input-only and relies on the board's.
    gpio_config_t cfg = {
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pin_bit_mask = 1ULL << PIN_BTN_RIGHT,
    };
    gpio_config(&cfg);
    gpio_config_t cfg_left = {
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pin_bit_mask = 1ULL << PIN_BTN_LEFT,
    };
    gpio_config(&cfg_left);

    xTaskCreate(input_task, "input", 3072, NULL, 5, NULL);
    ESP_LOGI(TAG_INPUT, "buttons ready (right=GPIO%d, left=GPIO%d)", PIN_BTN_RIGHT, PIN_BTN_LEFT);
}
