#include "display_model.h"

static struct {
    bool awake;
    ui_page_t page;
    int64_t wake_deadline_ms;
    uint32_t timeout_ms;
    bool flash_pending;
} m;

void display_model_init(uint8_t screen_timeout_s) {
    m.awake = false;
    m.page = PAGE_STATUS;
    m.wake_deadline_ms = 0;
    m.timeout_ms = (uint32_t)screen_timeout_s * 1000u;
    m.flash_pending = false;
}

static void refresh_deadline(int64_t now_ms) {
    m.wake_deadline_ms = now_ms + (int64_t)m.timeout_ms;
}

ui_effect_t display_model_action(ui_action_t action, int64_t now_ms) {
    // A press on a dark screen only wakes it — it does not also act.
    bool was_asleep = !m.awake;
    m.awake = true;
    refresh_deadline(now_ms);
    if (was_asleep) {
        m.page = PAGE_STATUS;
        return EFFECT_REDRAW;
    }

    switch (action) {
    case ACT_RIGHT_SHORT:
        m.page = (ui_page_t)((m.page + 1) % PAGE_COUNT);
        return EFFECT_REDRAW;
    case ACT_LEFT_SHORT:
        if (m.page == PAGE_MENU) {
            return EFFECT_TOGGLE_CATCH;
        }
        return EFFECT_REDRAW;
    case ACT_LEFT_HOLD:
        return EFFECT_ARM_OTA;
    case ACT_RIGHT_HOLD:
        return EFFECT_UNPAIR;
    default:
        return EFFECT_NONE;
    }
}

bool display_model_flash(int64_t now_ms) {
    m.awake = true;
    m.page = PAGE_STATUS;
    m.flash_pending = true;
    refresh_deadline(now_ms);
    return true;
}

bool display_model_tick(int64_t now_ms) {
    if (m.awake && now_ms >= m.wake_deadline_ms) {
        m.awake = false;
        m.flash_pending = false;
        return true;
    }
    return false;
}

bool display_model_awake(void) {
    return m.awake;
}

ui_page_t display_model_page(void) {
    return m.page;
}

bool display_model_flash_pending(void) {
    return m.flash_pending;
}

void display_model_clear_flash(void) {
    m.flash_pending = false;
}
