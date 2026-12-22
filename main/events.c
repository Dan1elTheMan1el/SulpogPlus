#include "events.h"

#include "log_tags.h"
#include "stats.h"

#include "esp_log.h"

// Implemented by the display module in a later milestone. Weak stub here so the catch
// engine can emit events before the screen exists; the real one overrides it at link time.
__attribute__((weak)) void display_on_event(pgp_event_t ev, bool skipped_new) {
    (void)ev;
    (void)skipped_new;
}

void events_emit(pgp_event_t ev, bool skipped_new) {
    switch (ev) {
    case EV_GAME_LINKED:
        stats_begin_session();
        break;
    case EV_GAME_UNLINKED:
        stats_persist();
        break;
    case EV_CAUGHT:
        stats_record_caught();
        break;
    case EV_FLED:
        stats_record_fled();
        break;
    case EV_ITEMS:
        stats_record_spin();
        break;
    default:
        break;
    }
    ESP_LOGD(TAG_STATS, "event %d%s", (int)ev, skipped_new ? " (skipped-new)" : "");
    display_on_event(ev, skipped_new);
}
