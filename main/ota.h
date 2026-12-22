#ifndef OTA_H
#define OTA_H

#include <stdbool.h>
#include <stdint.h>

// OTA is armed by a physical button hold; the companion app then pushes firmware over BLE
// (control + data characteristics on the config service). esp_ota with bootloader rollback:
// a freshly flashed image must be confirmed (ota_mark_valid) or the bootloader rolls it back.

typedef enum {
    OTA_IDLE = 0,
    OTA_ARMED,      // button-armed, waiting for the app
    OTA_RECEIVING,  // esp_ota_begin done, taking data
    OTA_ERROR,
    OTA_DONE,       // committed, about to reboot
} ota_state_t;

void ota_init(void);        // confirms a pending image (cancels rollback) and resets state
void ota_request_arm(void); // physical-consent latch
bool ota_is_armed(void);
ota_state_t ota_state(void);

// Driven by the config service. Return 0 on success, negative on error.
int ota_begin(void);                              // requires armed
int ota_write(const uint8_t* data, int len);      // requires receiving
int ota_end_and_reboot(void);                     // commit + reboot
void ota_abort(void);

#endif /* OTA_H */
