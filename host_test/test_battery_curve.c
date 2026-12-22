#include "../main/battery_curve.h"

#include <assert.h>
#include <stdio.h>

int main(void) {
    printf("test_battery_curve:\n");
    assert(battery_pct_from_mv(3000) == 0);     // below range
    assert(battery_pct_from_mv(3300) == 0);     // bottom breakpoint
    assert(battery_pct_from_mv(4200) == 100);   // top breakpoint
    assert(battery_pct_from_mv(4500) == 100);   // above range
    assert(battery_pct_from_mv(3700) == 25);    // exact breakpoint
    int mid = battery_pct_from_mv(3800);        // between 3750(40) and 3850(60)
    assert(mid > 40 && mid < 60);
    // monotonic non-decreasing across the range
    int prev = -1;
    for (int mv = 3200; mv <= 4300; mv += 10) {
        int p = battery_pct_from_mv(mv);
        assert(p >= prev);
        assert(p >= 0 && p <= 100);
        prev = p;
    }
    printf("  curve monotonic + clamped: ok\n");
    printf("test_battery_curve: all passed\n");
    return 0;
}
