#ifndef EVENTS_H
#define EVENTS_H

#include <stdbool.h>
#include <stdint.h>

// Things the firmware reacts to: link lifecycle plus the catch-engine events decoded from
// the game's LED writes. One choke point so stats and the display stay in sync.
typedef enum {
    EV_GAME_LINKED = 0,
    EV_GAME_UNLINKED,
    EV_POKEMON,       // registered species in range
    EV_NEW_POKEMON,   // new species in range (skipped when catch mode leaves new ones)
    EV_POKESTOP,      // stop in range
    EV_CAUGHT,
    EV_FLED,
    EV_ITEMS,         // got items from a stop (a successful spin)
    EV_BAG_FULL,
    EV_BOX_FULL,
    EV_BALLS_EMPTY,
} pgp_event_t;

// `skipped_new` is set on EV_NEW_POKEMON when the current catch mode did NOT press for it,
// so the display can give the one permitted unsolicited flash.
void events_emit(pgp_event_t ev, bool skipped_new);

#endif /* EVENTS_H */
