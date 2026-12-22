#include "stats.h"

#include "log_tags.h"
#include "nvs_store.h"

#include "esp_log.h"

#include <string.h>

#define STATS_KEY_CAUGHT "lt_caught"
#define STATS_KEY_FLED   "lt_fled"
#define STATS_KEY_SPINS  "lt_spins"

static stat_counts_t session;
static stat_counts_t lifetime;
static bool lifetime_dirty;

void stats_load(void) {
    memset(&session, 0, sizeof(session));
    memset(&lifetime, 0, sizeof(lifetime));
    kv_get_u32(STATS_KEY_CAUGHT, &lifetime.caught, 0);
    kv_get_u32(STATS_KEY_FLED, &lifetime.fled, 0);
    kv_get_u32(STATS_KEY_SPINS, &lifetime.spins, 0);
    lifetime_dirty = false;
    ESP_LOGI(TAG_STATS, "lifetime: caught=%lu fled=%lu spins=%lu",
        (unsigned long)lifetime.caught, (unsigned long)lifetime.fled, (unsigned long)lifetime.spins);
}

void stats_begin_session(void) {
    memset(&session, 0, sizeof(session));
}

void stats_record_caught(void) {
    session.caught++;
    lifetime.caught++;
    lifetime_dirty = true;
}

void stats_record_fled(void) {
    session.fled++;
    lifetime.fled++;
    lifetime_dirty = true;
}

void stats_record_spin(void) {
    session.spins++;
    lifetime.spins++;
    lifetime_dirty = true;
}

stat_counts_t stats_session(void) {
    return session;
}

stat_counts_t stats_lifetime(void) {
    return lifetime;
}

void stats_persist(void) {
    if (!lifetime_dirty) {
        return;
    }
    kv_set_u32(STATS_KEY_CAUGHT, lifetime.caught);
    kv_set_u32(STATS_KEY_FLED, lifetime.fled);
    kv_set_u32(STATS_KEY_SPINS, lifetime.spins);
    lifetime_dirty = false;
    ESP_LOGI(TAG_STATS, "lifetime flushed");
}
