# SulpogPlus v2 — architecture

Ground-up rewrite for the **TTGO T-Display** (ESP32, ST7789 135×240, two buttons on
GPIO0/GPIO35, side reset). Single-phone, one BLE link at a time, with a companion app for
provisioning, settings and OTA. ESP-IDF 5.4.1.

## Design decisions (locked)

- **One phone, ever.** A single stored bond; reconnect never re-pairs. No multi-slot logic.
- **One BLE link at a time** (`max_conn = 1`): the game *or* the app, never both. The board's
  own screen is the live display while playing.
- **Screen dark by default.** Wakes only on a button press (10 s timeout). The single
  exception is a skipped-new Pokémon, which flashes the screen so you can grab your phone.
- **Catch "all but new" by default.** Spin stops, catch registered (green) species, leave new
  (yellow) ones for a manual throw.
- **Keys uploaded from the app** on first run, stored in NVS. Generic firmware, no baked keys.
- **OTA kept**, armed by holding the left button (physical consent), flashed from the app.
- **Deep sleep** on battery after an idle timeout; never while USB-powered.

## Link state machine

```
UNPROVISIONED ──(app uploads keys)──▶ reboot ──▶ ADVERTISING
   advertise "SulpogPlus-Setup",            advertise as the Go Plus
   config service only                      │
                                            ├─(game connects + handshake)──▶ GAME_LINKED
                                            └─(app connects)───────────────▶ APP_LINKED
```

The public BLE address is set from the stored MAC before the controller starts, which is why
provisioning reboots.

## Modules (firmware, `main/`)

| Module | State | Role |
|---|---|---|
| `app_main` | done | boot, mode selection, reboot helper |
| `nvs_store` (`kv_`) | done | key-value wrappers over NVS |
| `keystore` | done | device keys (MAC/device key/blob): load, validate, provision, clear |
| `settings` | done | catch mode, screen/sleep timeouts, theme, new-alert; NVS-backed |
| `ble_core` | done (adv + config) | controller/Bluedroid, GAP, single-link gate, security/bond |
| `gatt_config` | done (provision+status) | private config service for the app |
| `gatt_goplus` | done (GATT + handshake) | Go Plus services + certificate handshake (single connection) |
| `pgp_crypto` | done (host-tested) | AES-128 CTR/hash/challenge, ported from pgpemu; keys passed in |
| `led_decode` | done (host-tested) | game LED writes → classified event + press decision (pure) |
| `catch_engine` | done | event → button-press schedule; all-but-new; single pending press |
| `events` | done | one sink: link lifecycle + catch events → stats (+ display later) |
| `stats` | done | session + lifetime counters, lifetime NVS-backed |
| `display` | done | ST7789 (esp_lcd), framebuffer + 8x8 font, three pages |
| `display_model` | done (host-tested) | pure wake/page/effect state machine |
| `input` | done | two buttons, short/hold → UI actions |
| `power` | done | deep-sleep policy (battery + idle), ext0 wake on right button |
| `battery` / `battery_curve` | done (curve host-tested) | ADC read + USB heuristic; pure LiPo curve |
| `ota` | done | button-armed esp_ota over BLE (begin/data/commit), rollback-confirmed on boot |

Pure modules (`led_decode`, `catch_engine`, `display_model`, `stats`, OTA framing) are written
to compile and unit-test on a host PC, with hardware glue kept thin.

## BLE services

- **Config service** (private 128-bit UUIDs, base `5b09xxxx-…`): provision (write, id `02`),
  status (read/notify, `03`), settings (read/write 6-byte wire form, `04`), stats (read/notify
  6x u32, `05`), OTA control (write 1-byte command, `06`), OTA data (write-no-response chunk,
  `07`). OTA begin is refused unless the device was armed by the left-button hold.
- **Go Plus services** (next milestone): battery, LED/button, certificate/auth. Exact UUIDs,
  blob handling and the AES handshake are ported byte-for-byte from `shortcuts/pgpemu`.

## Provisioning payload

`[fmt=0x01][MAC 6][device key 16][blob 256]` = 279 bytes, one write (local MTU 517). The app
produces this from the keys dumped off your own Plus (`read_flash_data.py` format).

## Partitions / OTA

4 MB flash, two 1.5 MB app slots (`ota_0`/`ota_1`) + `otadata`, with bootloader rollback on.

## Milestones

1. **done** — scaffold, build, advertise, provisioning over BLE.
2. **done (needs real keys + hardware to verify pairing)** — Go Plus GATT services, raw
   advertising, and the full + reconnect certificate handshake. Reconnect is in-memory
   (same-boot); a cross-boot NVS session cache can come later. LED writes feed the catch engine.
3. **done (host-tested; needs hardware to verify live presses)** — LED decode + catch engine
   (all-but-new), button-press notify to the game, session/lifetime stats, event sink.
4. **done (host-tested logic; needs the board to verify panel/pins)** — display (button-only
   wake, status/lifetime/menu pages, skipped-new flash), input (short/hold), power (deep sleep
   on battery after idle, ext0 wake on the right button), battery (ADC + curve). ST7789
   offsets/mirror and the USB-detect threshold in `board_pins.h`/`battery.c` may need a tweak
   on hardware.
5. **done** — OTA (button-armed, esp_ota over BLE, rollback-confirmed) + settings and stats
   characteristics on the config service.
6. **done (source + CI; builds in GitHub Actions, untested on a phone)** — companion Android
   app (Kotlin/Compose) under `companion/`: scan/connect, key provisioning, settings, live
   stats, and OTA upload over the config service. APK is built by the `Companion APK` workflow.
