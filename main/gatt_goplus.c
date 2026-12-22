#include "gatt_goplus.h"

#include "esp_log.h"
#include "log_tags.h"

// Placeholder until the Go Plus services + handshake are ported from pgpemu.
void gatt_goplus_handle_event(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param) {
    (void)gatts_if;
    (void)param;
    if (event == ESP_GATTS_REG_EVT) {
        ESP_LOGW(TAG_GOP, "Go Plus GATT not implemented yet (next milestone)");
    }
}
