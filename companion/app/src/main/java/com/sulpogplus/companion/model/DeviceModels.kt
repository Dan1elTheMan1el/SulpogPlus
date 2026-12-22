package com.sulpogplus.companion.model

// Catch modes mirror the firmware's catch_mode_t.
enum class CatchMode(val code: Int, val label: String) {
    OFF(0, "Off"),
    ALL(1, "All"),
    NEW_ONLY(2, "New only"),
    ALL_BUT_NEW(3, "All but new");

    companion object {
        fun from(code: Int) = entries.firstOrNull { it.code == code } ?: ALL_BUT_NEW
    }
}

// 6-byte settings wire form: [catch][screen_s][sleep_lo][sleep_hi][theme][new_alert]
data class Settings(
    val catchMode: CatchMode = CatchMode.ALL_BUT_NEW,
    val screenTimeoutS: Int = 10,
    val sleepMin: Int = 5,
    val theme: Int = 0,
    val newAlert: Boolean = true,
) {
    fun encode(): ByteArray = byteArrayOf(
        catchMode.code.toByte(),
        screenTimeoutS.toByte(),
        (sleepMin and 0xFF).toByte(),
        ((sleepMin shr 8) and 0xFF).toByte(),
        theme.toByte(),
        if (newAlert) 1 else 0,
    )

    companion object {
        fun decode(b: ByteArray): Settings? {
            if (b.size < 6) return null
            return Settings(
                catchMode = CatchMode.from(b[0].toInt() and 0xFF),
                screenTimeoutS = b[1].toInt() and 0xFF,
                sleepMin = (b[2].toInt() and 0xFF) or ((b[3].toInt() and 0xFF) shl 8),
                theme = b[4].toInt() and 0xFF,
                newAlert = b[5].toInt() != 0,
            )
        }
    }
}

// 6x u32 LE: session caught/spins/fled, lifetime caught/spins/fled
data class Stats(
    val sessionCaught: Long = 0, val sessionSpins: Long = 0, val sessionFled: Long = 0,
    val lifeCaught: Long = 0, val lifeSpins: Long = 0, val lifeFled: Long = 0,
) {
    companion object {
        private fun u32(b: ByteArray, i: Int): Long =
            (b[i].toLong() and 0xFF) or
                ((b[i + 1].toLong() and 0xFF) shl 8) or
                ((b[i + 2].toLong() and 0xFF) shl 16) or
                ((b[i + 3].toLong() and 0xFF) shl 24)

        fun decode(b: ByteArray): Stats? {
            if (b.size < 24) return null
            return Stats(u32(b, 0), u32(b, 4), u32(b, 8), u32(b, 12), u32(b, 16), u32(b, 20))
        }
    }
}

// 5-byte status: [mode][provisioned][verMaj][verMin][otaState]
data class Status(
    val mode: Int = 0,
    val provisioned: Boolean = false,
    val verMajor: Int = 0,
    val verMinor: Int = 0,
    val otaState: Int = 0,
) {
    val modeLabel: String
        get() = when (mode) {
            0 -> "Setup"
            1 -> "Advertising"
            2 -> "Game linked"
            3 -> "App linked"
            else -> "?"
        }
    val otaLabel: String
        get() = when (otaState) {
            0 -> "Idle"; 1 -> "Armed"; 2 -> "Receiving"; 3 -> "Error"; 4 -> "Done"; else -> "?"
        }

    companion object {
        fun decode(b: ByteArray): Status? {
            if (b.size < 5) return null
            return Status(
                b[0].toInt() and 0xFF,
                (b[1].toInt() and 0xFF) != 0,
                b[2].toInt() and 0xFF,
                b[3].toInt() and 0xFF,
                b[4].toInt() and 0xFF,
            )
        }
    }
}

// Device keys the user owns, entered once and uploaded.
data class DeviceKeys(val mac: ByteArray, val deviceKey: ByteArray, val blob: ByteArray) {
    fun toProvisionPayload(fmt: Int): ByteArray {
        require(mac.size == 6 && deviceKey.size == 16 && blob.size == 256)
        val out = ByteArray(1 + 6 + 16 + 256)
        out[0] = fmt.toByte()
        mac.copyInto(out, 1)
        deviceKey.copyInto(out, 7)
        blob.copyInto(out, 23)
        return out
    }

    companion object {
        /** Parse a MAC like "98:B6:E9:16:1D:29" or "98B6E9161D29". */
        fun parseMac(s: String): ByteArray? {
            val hex = s.replace(":", "").replace("-", "").trim()
            if (hex.length != 12) return null
            return hexToBytes(hex)
        }

        fun hexToBytes(s: String): ByteArray? {
            val clean = s.trim().replace(" ", "").replace("\n", "")
            if (clean.length % 2 != 0) return null
            return try {
                ByteArray(clean.length / 2) { i ->
                    clean.substring(i * 2, i * 2 + 2).toInt(16).toByte()
                }
            } catch (e: NumberFormatException) {
                null
            }
        }
    }
}
