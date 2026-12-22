#ifndef KEYSTORE_H
#define KEYSTORE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

// The per-device Go Plus material, supplied once by the companion app and kept in NVS.
//   MAC         6 bytes   the BLE public address the board advertises with
//   device key  16 bytes  AES key for the certificate handshake
//   blob        256 bytes the certificate challenge blob
#define KEY_MAC_LEN 6
#define KEY_DEVKEY_LEN 16
#define KEY_BLOB_LEN 256

// Provisioning payload the app writes: [fmt=0x01][mac 6][device key 16][blob 256].
#define KEY_PROVISION_FMT 0x01
#define KEY_PROVISION_LEN (1 + KEY_MAC_LEN + KEY_DEVKEY_LEN + KEY_BLOB_LEN)

typedef enum {
    KEY_PROV_OK = 0,
    KEY_PROV_BAD_LEN,
    KEY_PROV_BAD_FMT,
    KEY_PROV_STORE_FAILED,
} key_prov_result_t;

// Loads stored material into RAM. Returns true if fully provisioned.
bool keystore_load(void);
bool keystore_is_provisioned(void);

// Valid only once provisioned; copy out into caller buffers.
void keystore_get_mac(uint8_t out[KEY_MAC_LEN]);
void keystore_get_device_key(uint8_t out[KEY_DEVKEY_LEN]);
const uint8_t* keystore_blob(void);  // KEY_BLOB_LEN bytes

// Validates and stores a provisioning payload, then marks provisioned.
key_prov_result_t keystore_provision(const uint8_t* payload, size_t len);

// Forgets all material (returns to UNPROVISIONED after reboot).
void keystore_clear(void);

#endif /* KEYSTORE_H */
