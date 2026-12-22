#ifndef GATT_CONFIG_H
#define GATT_CONFIG_H

#include "esp_gatts_api.h"

#include <stdbool.h>

// Private "config" GATT service used by the companion app for provisioning, settings, stats
// and OTA. Its own 128-bit UUIDs, distinct from the Go Plus services. It shares the single
// GATT app/interface with gatt_goplus; ble_core dispatches events to both by attribute handle.
//
// Milestone 1/2 characteristics:
//   - provision (write)       : [fmt][mac 6][device key 16][blob 256]; stores keys, reboots
//   - status    (read/notify) : [mode][provisioned][ver major][ver minor]
// Settings, stats and OTA are added later.

void gatt_config_create_table(esp_gatt_if_t gatts_if);
// On ESP_GATTS_CREAT_ATTR_TAB_EVT: stores handles if the table is ours; returns true if matched.
bool gatt_config_on_attr_tab(esp_ble_gatts_cb_param_t* param);
// On a write: returns true if the handle belongs to this service.
bool gatt_config_on_write(esp_ble_gatts_cb_param_t* param);
void gatt_config_on_connect(uint16_t conn_id);
void gatt_config_on_disconnect(void);
void gatt_config_notify_status(void);

#endif /* GATT_CONFIG_H */
