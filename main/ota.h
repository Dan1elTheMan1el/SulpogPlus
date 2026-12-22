#ifndef OTA_H
#define OTA_H

#include <stdbool.h>

// OTA is armed by a physical button hold; the companion app then pushes firmware over BLE.
// Full implementation lands in milestone 5; this is the arm/latch the display drives.

void ota_init(void);
void ota_request_arm(void);  // physical-consent latch
bool ota_is_armed(void);

#endif /* OTA_H */
