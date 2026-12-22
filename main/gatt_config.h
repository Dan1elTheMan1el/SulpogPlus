#ifndef GATT_CONFIG_H
#define GATT_CONFIG_H

#include "esp_gatts_api.h"

// Private "config" GATT service used by the companion app for provisioning, settings,
// stats and OTA. Its own 128-bit UUIDs, distinct from the Go Plus services the game uses.
//
// Milestone 1 exposes:
//   - provision (write)        : [fmt][mac 6][device key 16][blob 256]; stores keys, reboots
//   - status    (read/notify)  : [mode][provisioned][ver major][ver minor]
// Settings, stats and OTA characteristics are added in later milestones.

#define GATT_CONFIG_APP_ID 0

// Called by ble_core for every GATTS event on the config interface.
void gatt_config_handle_event(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param);

// Push a fresh status value to a subscribed app (e.g. after a mode change).
void gatt_config_notify_status(void);

#endif /* GATT_CONFIG_H */
