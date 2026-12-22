#include "battery_curve.h"

// Breakpoints of a typical single-cell LiPo resting curve: {millivolts, percent}, ascending.
// Linear interpolation between points; flat outside the ends.
static const struct {
    int mv;
    int pct;
} CURVE[] = {
    { 3300, 0 },
    { 3600, 10 },
    { 3700, 25 },
    { 3750, 40 },
    { 3850, 60 },
    { 3950, 75 },
    { 4100, 90 },
    { 4200, 100 },
};

int battery_pct_from_mv(int vbat_mv) {
    const int n = sizeof(CURVE) / sizeof(CURVE[0]);
    if (vbat_mv <= CURVE[0].mv) {
        return 0;
    }
    if (vbat_mv >= CURVE[n - 1].mv) {
        return 100;
    }
    for (int i = 1; i < n; i++) {
        if (vbat_mv < CURVE[i].mv) {
            int dv = CURVE[i].mv - CURVE[i - 1].mv;
            int dp = CURVE[i].pct - CURVE[i - 1].pct;
            return CURVE[i - 1].pct + (vbat_mv - CURVE[i - 1].mv) * dp / dv;
        }
    }
    return 100;
}
