#ifndef GATT_GOPLUS_H
#define GATT_GOPLUS_H

#include "esp_gatts_api.h"

// The Go Plus GATT services the game talks to: battery, the LED/button service, and the
// certificate/auth service. Registered only once the device is provisioned.
//
// NOT YET IMPLEMENTED. The exact service/characteristic UUIDs, the certificate blob
// handling, and the AES challenge-response handshake are ported from shortcuts/pgpemu in
// the next milestone (they must match byte-for-byte or the game won't pair). This stub lets
// the project build and reserves the second GATT app id.

#define GATT_GOPLUS_APP_ID 1

void gatt_goplus_handle_event(esp_gatts_cb_event_t event, esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param);

#endif /* GATT_GOPLUS_H */
