#ifndef BLE_CORE_H
#define BLE_CORE_H

#include <stdbool.h>

// Brings up the BLE stack: sets the public address from the keystore (if provisioned),
// starts the controller + Bluedroid, registers the GATT profiles, and begins advertising
// in the mode that matches whether we have keys yet. One link at a time.
void ble_core_init(void);

// Restart advertising (after a disconnect, or a mode change).
void ble_core_start_advertising(void);

// True while a peer is connected.
bool ble_core_is_connected(void);

#endif /* BLE_CORE_H */
