#ifndef GATT_GOPLUS_H
#define GATT_GOPLUS_H

#include "esp_gatts_api.h"

#include <stdbool.h>
#include <stdint.h>

// The Go Plus GATT services the game talks to — battery, LED/button, and the certificate
// service — plus the AES certificate handshake, ported from shortcuts/pgpemu for a single
// connection (this board only ever talks to one phone).
//
// UUIDs, the attribute layout, and the handshake byte sequences are kept exactly as pgpemu
// has them; the game validates them precisely. ble_core owns the single GATT app and
// dispatches events here by attribute handle.

// Handshake progress for the one active link. Values match pgpemu's pgp_cert_state_t.
typedef enum {
    PGP_CERT_FRESH = 0,
    PGP_CERT_FULL_CHALLENGE_SENT = 1,
    PGP_CERT_FULL_RESPONSE_PENDING = 2,
    PGP_CERT_RECON_CHALLENGE_SENT = 3,
    PGP_CERT_RECON_RESPONSE_PENDING = 4,
    PGP_CERT_RECON_ESTABLISHED_PENDING = 5,
    PGP_CERT_DONE = 6,
} pgp_cert_state_t;

// Go Plus advertising (raw bytes identical to a real device). Set by ble_core when provisioned.
void gatt_goplus_configure_adv(void);

// Creates the battery / LED-button / certificate attribute tables under the shared interface.
void gatt_goplus_create_tables(esp_gatt_if_t gatts_if);

// On ESP_GATTS_CREAT_ATTR_TAB_EVT: stores handles + starts the service if the table is ours.
bool gatt_goplus_on_attr_tab(esp_ble_gatts_cb_param_t* param);

// On read: serves the certificate read-slice itself; returns true if the handle is ours.
bool gatt_goplus_on_read(esp_gatt_if_t gatts_if, esp_ble_gatts_cb_param_t* param);

// On write: drives the handshake / accepts LED writes. Returns true if handled; sets
// *suppress_rsp when no ATT write response should be sent (LED).
bool gatt_goplus_on_write(esp_ble_gatts_cb_param_t* param, bool* suppress_rsp);

void gatt_goplus_on_connect(esp_gatt_if_t gatts_if, uint16_t conn_id);
void gatt_goplus_on_disconnect(void);
void gatt_goplus_set_mtu(uint16_t mtu);

// True once the handshake has fully completed on the current link.
bool gatt_goplus_is_linked(void);

// Notify the game of a button press (2-byte little-endian sample bitmap). Called by the
// catch engine from its press timer.
void gatt_goplus_send_button(const uint8_t pattern[2]);

#endif /* GATT_GOPLUS_H */
