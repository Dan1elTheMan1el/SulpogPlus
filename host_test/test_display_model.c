// Host test for the pure UI state machine.
#include "../main/display_model.h"

#include <assert.h>
#include <stdio.h>

static void test_wake_and_timeout(void) {
    display_model_init(10);  // 10s timeout
    assert(!display_model_awake());

    // First press only wakes; it does not cycle off the status page.
    assert(display_model_action(ACT_RIGHT_SHORT, 1000) == EFFECT_REDRAW);
    assert(display_model_awake());
    assert(display_model_page() == PAGE_STATUS);

    // Still awake just before the deadline, asleep after.
    assert(!display_model_tick(9000));
    assert(display_model_awake());
    assert(display_model_tick(11001));
    assert(!display_model_awake());
    printf("  wake + timeout: ok\n");
}

static void test_page_cycle(void) {
    display_model_init(10);
    display_model_action(ACT_RIGHT_SHORT, 0);  // wake -> STATUS
    assert(display_model_page() == PAGE_STATUS);
    display_model_action(ACT_RIGHT_SHORT, 100);
    assert(display_model_page() == PAGE_TOTALS);
    display_model_action(ACT_RIGHT_SHORT, 200);
    assert(display_model_page() == PAGE_MENU);
    display_model_action(ACT_RIGHT_SHORT, 300);
    assert(display_model_page() == PAGE_STATUS);  // wraps
    printf("  page cycle: ok\n");
}

static void test_effects(void) {
    display_model_init(10);
    display_model_action(ACT_RIGHT_SHORT, 0);  // wake
    // left-short only toggles catch on the menu page
    assert(display_model_action(ACT_LEFT_SHORT, 10) == EFFECT_REDRAW);  // on STATUS: no toggle
    display_model_action(ACT_RIGHT_SHORT, 20);  // -> TOTALS
    display_model_action(ACT_RIGHT_SHORT, 30);  // -> MENU
    assert(display_model_action(ACT_LEFT_SHORT, 40) == EFFECT_TOGGLE_CATCH);
    // holds work from any page
    assert(display_model_action(ACT_LEFT_HOLD, 50) == EFFECT_ARM_OTA);
    assert(display_model_action(ACT_RIGHT_HOLD, 60) == EFFECT_UNPAIR);
    printf("  effects: ok\n");
}

static void test_hold_while_asleep_only_wakes(void) {
    display_model_init(10);
    // A hold on a dark screen should just wake, not arm OTA / unpair.
    assert(display_model_action(ACT_LEFT_HOLD, 0) == EFFECT_REDRAW);
    assert(display_model_awake());
    // Now a real hold takes effect.
    assert(display_model_action(ACT_LEFT_HOLD, 100) == EFFECT_ARM_OTA);
    printf("  hold-while-asleep guarded: ok\n");
}

static void test_flash(void) {
    display_model_init(10);
    assert(!display_model_awake());
    assert(display_model_flash(500));
    assert(display_model_awake());
    assert(display_model_page() == PAGE_STATUS);
    assert(display_model_flash_pending());
    display_model_clear_flash();
    assert(!display_model_flash_pending());
    printf("  skipped-new flash: ok\n");
}

int main(void) {
    printf("test_display_model:\n");
    test_wake_and_timeout();
    test_page_cycle();
    test_effects();
    test_hold_while_asleep_only_wakes();
    test_flash();
    printf("test_display_model: all passed\n");
    return 0;
}
