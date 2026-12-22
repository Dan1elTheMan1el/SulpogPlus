#include "ota.h"

#include "log_tags.h"

#include "esp_log.h"

// Milestone 5 fills in the esp_ota flow + the config-service OTA characteristic.
// For now the display can arm the latch so the plumbing and the menu are in place.

static bool s_armed;

void ota_init(void) {
    s_armed = false;
}

void ota_request_arm(void) {
    s_armed = true;
    ESP_LOGW(TAG_OTA, "OTA armed by button; awaiting app push");
}

bool ota_is_armed(void) {
    return s_armed;
}
