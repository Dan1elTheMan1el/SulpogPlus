#ifndef STATS_H
#define STATS_H

#include <stdbool.h>
#include <stdint.h>

// Counters shown on the display. Session counters reset when a game link starts;
// lifetime counters persist in NVS and accumulate across sessions.
typedef struct {
    uint32_t caught;
    uint32_t fled;
    uint32_t spins;   // items received from stops
} stat_counts_t;

void stats_load(void);          // loads lifetime totals from NVS
void stats_begin_session(void); // zeroes the session counters (call on game link)

void stats_record_caught(void);
void stats_record_fled(void);
void stats_record_spin(void);

stat_counts_t stats_session(void);
stat_counts_t stats_lifetime(void);

// Flush lifetime totals to NVS if they changed since the last flush. Call on unlink /
// before sleep rather than on every catch, to spare flash.
void stats_persist(void);

#endif /* STATS_H */
