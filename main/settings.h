#ifndef SETTINGS_H
#define SETTINGS_H

#include <stdbool.h>
#include <stdint.h>

// Auto-catch behaviour. "All but new" is the default: spin stops, catch species the account
// has already registered (green), and leave new species (yellow) for the player.
typedef enum {
    CATCH_OFF = 0,
    CATCH_ALL = 1,
    CATCH_NEW_ONLY = 2,
    CATCH_ALL_BUT_NEW = 3,
} catch_mode_t;
#define CATCH_MODE_MAX CATCH_ALL_BUT_NEW

// User-facing settings, persisted in NVS. Times in seconds; theme is an accent index.
typedef struct {
    uint8_t catch_mode;    // catch_mode_t
    uint8_t screen_timeout_s;  // screen stays lit this long after a wake
    uint16_t sleep_min;    // deep sleep after this many idle minutes on battery; 0 = never
    uint8_t theme;         // accent colour index
    bool new_alert;        // flash the screen for a skipped-new Pokémon (the one unsolicited wake)
} settings_t;

// Fixed 6-byte wire form shared by NVS and the BLE settings characteristic.
#define SETTINGS_BLOB_LEN 6

void settings_load(void);
settings_t settings_get(void);
// Validates and stores; returns false (and changes nothing) on an out-of-range field.
bool settings_set(const settings_t* s);

// Serialize current settings into the 6-byte wire form (for the BLE read).
void settings_encode(uint8_t out[SETTINGS_BLOB_LEN]);
// Decode, validate and store a 6-byte wire form (from the BLE write). False if invalid.
bool settings_set_from_blob(const uint8_t in[SETTINGS_BLOB_LEN]);

#endif /* SETTINGS_H */
