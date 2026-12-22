package com.sulpogplus.companion.ble

import java.util.UUID

// Private config service. The firmware stores its 128-bit UUIDs little-endian; in standard
// (big-endian) form the base is 5b0900XX-9e2a-4b1d-8f10-a1b2c3d4e5f6, XX = the id byte.
object ConfigUuids {
    private fun u(id: Int): UUID =
        UUID.fromString("5b0900%02x-9e2a-4b1d-8f10-a1b2c3d4e5f6".format(id))

    val SERVICE: UUID = u(0x01)
    val PROVISION: UUID = u(0x02)   // write: [fmt][mac6][devkey16][blob256]
    val STATUS: UUID = u(0x03)      // read/notify: [mode][provisioned][verMaj][verMin][otaState]
    val SETTINGS: UUID = u(0x04)    // read/write: 6-byte settings
    val STATS: UUID = u(0x05)       // read/notify: 6x u32 LE
    val OTA_CTRL: UUID = u(0x06)    // write: 1 byte (1 begin, 2 commit, 3 abort)
    val OTA_DATA: UUID = u(0x07)    // write-no-response: firmware chunk

    val CCCD: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")

    const val PROVISION_FMT = 0x01
    const val PROVISION_LEN = 1 + 6 + 16 + 256  // 279
}
