# SulpogPlus v2

A Pokémon GO Plus emulator for the **TTGO T-Display** (ESP32), rewritten from the ground up:
single-phone, rock-solid pairing, a screen that stays dark until you want it, and a companion
app for setup, settings and over-the-air updates.

> This is the `rewrite-tdisplay` branch — a clean rebuild. The original Sulpog+ lives on
> `master`.

## Status

Early. Milestone 1 (project scaffold, BLE bring-up, advertising, and key provisioning over
BLE) builds and runs. The Go Plus handshake that actually pairs with the game, the display,
catch logic, deep sleep and OTA are in progress. See [`docs/ARCHITECTURE.md`](docs/ARCHITECTURE.md).

## Design in one line

One phone, one BLE link at a time, dark screen by default, "catch all but new", keys loaded
from the app, OTA kept but armed by a physical button.

## Build

ESP-IDF 5.4.1, target `esp32`:

```bash
idf.py set-target esp32
idf.py build
idf.py -p <PORT> flash monitor     # e.g. /dev/cu.usbserial-XXXX on macOS
```

On first boot with no keys it advertises as **SulpogPlus-Setup**; the companion app sends your
device material and it reboots as your Go Plus.

## Getting your device keys

You supply the keys from a Plus you own (they are not included). The companion app accepts the
same values the flash-dump tooling produces (MAC, 16-byte device key, 256-byte blob).
