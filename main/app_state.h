#ifndef APP_STATE_H
#define APP_STATE_H

#include <stdbool.h>
#include <stdint.h>

// The single-link state machine. One BLE connection at a time; who is on it
// decides the mode.
typedef enum {
    APP_UNPROVISIONED,  // no keys yet: advertise a setup name, accept the config service only
    APP_ADVERTISING,    // provisioned, idle: advertise as the Go Plus, waiting for a link
    APP_GAME_LINKED,    // the game connected and passed the handshake
    APP_APP_LINKED,     // the companion app connected to the config service
} app_mode_t;

// What a connected peer is talking to. Decided by which service it uses first.
typedef enum {
    PEER_NONE = 0,
    PEER_GAME,
    PEER_CONFIG,
} peer_kind_t;

app_mode_t app_mode(void);
void app_set_mode(app_mode_t mode);

// Request a clean reboot (used after provisioning, so the new MAC takes effect).
void app_reboot(const char* reason);

#endif /* APP_STATE_H */
