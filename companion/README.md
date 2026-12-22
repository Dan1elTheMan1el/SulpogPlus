# SulpogPlus companion app

Android (Kotlin/Compose) app that talks to the SulpogPlus firmware's private BLE config
service. One device, one BLE link at a time.

## What it does

- **Device** — scan for `SulpogPlus-Setup` (unprovisioned) or `Pokemon GO Plus` (provisioned),
  connect, and show live status + session/lifetime stats.
- **Keys** — upload your own Go Plus keys once (MAC, 16-byte device key, 256-byte blob). They
  are stored on the device; the firmware reboots and starts advertising as a Go Plus.
- **Settings** — catch mode (off / all / new only / all but new), screen timeout, deep-sleep
  timeout, and the skipped-new screen flash.
- **Update** — arm OTA with the left-button hold on the board, pick the firmware `.bin`, and
  stream it over BLE. The device verifies and reboots (bootloader rollback protects a bad flash).

## Building

No Gradle wrapper jar is committed. Either:

- **CI (easiest):** push to `rewrite-tdisplay`; the `Companion APK` GitHub Action builds a debug
  APK and uploads it as a workflow artifact. Or trigger it manually (workflow_dispatch).
- **Locally:** with Android Studio, open `companion/` and let it generate the wrapper, or run
  `gradle wrapper && ./gradlew assembleDebug` with a local Gradle 8.9+.

## BLE wire formats

Config service `5b090001-9e2a-4b1d-8f10-a1b2c3d4e5f6`; characteristics share the base with the
id byte at position 4 (`...0002` provision, `0003` status, `0004` settings, `0005` stats,
`0006` OTA control, `0007` OTA data). Formats mirror the firmware and live in
`model/DeviceModels.kt`.
