#include "power.h"

#include "battery.h"
#include "board_pins.h"
#include "display.h"
#include "gatt_goplus.h"
#include "log_tags.h"
#include "settings.h"
#include "stats.h"

#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define CHECK_MS 1000

static volatile int64_t s_last_activity_ms;

static int64_t now_ms(void) {
    return esp_timer_get_time() / 1000;
}

void power_note_activity(void) {
    s_last_activity_ms = now_ms();
}

static void enter_deep_sleep(void) {
    ESP_LOGI(TAG_PWR, "idle on battery — entering deep sleep");
    stats_persist();
    display_power_off();
    // Wake when the right button (GPIO0, RTC-capable) is pressed (pulled low).
    esp_sleep_enable_ext0_wakeup((gpio_num_t)PIN_BTN_RIGHT, 0);
    esp_deep_sleep_start();  // does not return
}

static void power_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(CHECK_MS));

        settings_t st = settings_get();
        if (st.sleep_min == 0) {
            power_note_activity();  // sleep disabled: stay awake
            continue;
        }
        // Never sleep on USB, while the game is linked, or while the screen is on.
        if (battery_on_usb() || gatt_goplus_is_linked() || display_awake()) {
            power_note_activity();
            continue;
        }
        int64_t idle = now_ms() - s_last_activity_ms;
        if (idle >= (int64_t)st.sleep_min * 60 * 1000) {
            enter_deep_sleep();
        }
    }
}

void power_init(void) {
    power_note_activity();
    xTaskCreate(power_task, "power", 3072, NULL, 4, NULL);
    esp_reset_reason_t rr = esp_reset_reason();
    if (esp_sleep_get_wakeup_cause() == ESP_SLEEP_WAKEUP_EXT0) {
        ESP_LOGI(TAG_PWR, "woke from deep sleep (button)");
    }
    (void)rr;
}
