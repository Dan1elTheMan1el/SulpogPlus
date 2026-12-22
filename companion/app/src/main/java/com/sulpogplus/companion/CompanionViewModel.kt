package com.sulpogplus.companion

import android.app.Application
import android.bluetooth.BluetoothDevice
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateListOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.lifecycle.AndroidViewModel
import com.sulpogplus.companion.ble.BleClient
import com.sulpogplus.companion.ble.ConfigUuids
import com.sulpogplus.companion.model.DeviceKeys
import com.sulpogplus.companion.model.Settings
import com.sulpogplus.companion.model.Stats
import com.sulpogplus.companion.model.Status

enum class ConnState { IDLE, SCANNING, CONNECTING, CONNECTED, READY }

class CompanionViewModel(app: Application) : AndroidViewModel(app) {

    private val ble = BleClient(app.applicationContext)

    var conn by mutableStateOf(ConnState.IDLE)
        private set
    val devices = mutableStateListOf<Pair<BluetoothDevice, String>>()
    var status by mutableStateOf<Status?>(null)
        private set
    var settings by mutableStateOf<Settings?>(null)
        private set
    var stats by mutableStateOf<Stats?>(null)
        private set
    var message by mutableStateOf<String?>(null)
    var otaSent by mutableStateOf(0)
        private set
    var otaTotal by mutableStateOf(0)
        private set
    var otaRunning by mutableStateOf(false)
        private set

    init {
        ble.onScan = { device, name ->
            if (devices.none { it.first.address == device.address }) devices.add(device to name)
        }
        ble.onConnected = { conn = ConnState.CONNECTED }
        ble.onDisconnected = {
            conn = ConnState.IDLE
            status = null; settings = null; stats = null
            otaRunning = false
        }
        ble.onReady = {
            conn = ConnState.READY
            ble.subscribeAll()
        }
        ble.onStatus = { Status.decode(it)?.let { s -> status = s } }
        ble.onSettings = { Settings.decode(it)?.let { s -> settings = s } }
        ble.onStats = { Stats.decode(it)?.let { s -> stats = s } }
        ble.onInfo = { message = it }
        ble.onError = { message = it }
        ble.onOtaProgress = { sent, total -> otaSent = sent; otaTotal = total }
        ble.onOtaDone = { otaRunning = false; message = "Firmware sent; device will reboot" }
    }

    fun startScan() {
        devices.clear()
        conn = ConnState.SCANNING
        ble.startScan()
    }

    fun stopScan() {
        ble.stopScan()
        if (conn == ConnState.SCANNING) conn = ConnState.IDLE
    }

    fun connect(device: BluetoothDevice) {
        conn = ConnState.CONNECTING
        ble.connect(device)
    }

    fun disconnect() = ble.disconnect()

    fun refresh() = ble.refresh()

    /** Returns an error string, or null on success. */
    fun provision(macText: String, keyHex: String, blobHex: String): String? {
        val mac = DeviceKeys.parseMac(macText) ?: return "MAC must be 6 bytes (e.g. 98:B6:E9:16:1D:29)"
        val key = DeviceKeys.hexToBytes(keyHex) ?: return "Device key is not valid hex"
        if (key.size != 16) return "Device key must be 16 bytes (32 hex chars)"
        val blob = DeviceKeys.hexToBytes(blobHex) ?: return "Blob is not valid hex"
        if (blob.size != 256) return "Blob must be 256 bytes (512 hex chars)"
        ble.provision(DeviceKeys(mac, key, blob).toProvisionPayload(ConfigUuids.PROVISION_FMT))
        message = "Keys uploaded; device will reboot and advertise as a Go Plus"
        return null
    }

    fun applySettings(s: Settings) {
        settings = s
        ble.writeSettings(s.encode())
    }

    fun uploadFirmware(bin: ByteArray) {
        if (bin.isEmpty()) {
            message = "Firmware file is empty"
            return
        }
        otaRunning = true
        otaSent = 0
        otaTotal = bin.size
        ble.uploadFirmware(bin)
    }
}
