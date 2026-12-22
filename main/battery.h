#ifndef BATTERY_H
#define BATTERY_H

#include <stdbool.h>

void battery_init(void);

int battery_millivolts(void);  // battery terminal voltage in mV (0 if unread)
int battery_percent(void);     // 0..100
bool battery_on_usb(void);     // best-effort: true when USB/charging (voltage near/above full)

#endif /* BATTERY_H */
