#include "app_state.h"
#include "battery.h"
#include "ble_core.h"
#include "catch_engine.h"
#include "display.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "input.h"
#include "keystore.h"
#include "log_tags.h"
#include "nvs_store.h"
#include "ota.h"
#include "power.h"
#include "settings.h"
#include "stats.h"

static app_mode_t g_mode;

app_mode_t app_mode(void) {
    return g_mode;
}

void app_set_mode(app_mode_t mode) {
    g_mode = mode;
}

static void reboot_cb(void* arg) {
    (void)arg;
    esp_restart();
}

void app_reboot(const char* reason) {
    ESP_LOGW(TAG_APP, "reboot: %s", reason ? reason : "");
    // Short delay so a BLE write response / log flushes before the restart.
    static esp_timer_handle_t timer;
    if (!timer) {
        const esp_timer_create_args_t args = { .callback = reboot_cb, .name = "reboot" };
        esp_timer_create(&args, &timer);
    }
    esp_timer_start_once(timer, 500 * 1000);
}

void app_main(void) {
    ESP_LOGI(TAG_APP, "SulpogPlus v2 starting");
    kv_init();
    keystore_load();
    settings_load();
    stats_load();
    catch_engine_init();
    ota_init();
    battery_init();
    display_init();

    g_mode = keystore_is_provisioned() ? APP_ADVERTISING : APP_UNPROVISIONED;
    ESP_LOGI(TAG_APP, "mode: %s", g_mode == APP_ADVERTISING ? "advertising (provisioned)" : "unprovisioned (setup)");

    ble_core_init();
    input_init();
    power_init();
}
