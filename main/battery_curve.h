#ifndef BATTERY_CURVE_H
#define BATTERY_CURVE_H

// Pure LiPo discharge curve: battery terminal millivolts -> 0..100 %.
// Clamped at both ends. Host-tested, no hardware dependencies.
int battery_pct_from_mv(int vbat_mv);

#endif /* BATTERY_CURVE_H */
