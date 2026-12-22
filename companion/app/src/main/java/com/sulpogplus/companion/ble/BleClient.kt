package com.sulpogplus.companion.ble

import android.annotation.SuppressLint
import android.bluetooth.BluetoothDevice
import android.bluetooth.BluetoothGatt
import android.bluetooth.BluetoothGattCallback
import android.bluetooth.BluetoothGattCharacteristic
import android.bluetooth.BluetoothGattDescriptor
import android.bluetooth.BluetoothManager
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.util.Log
import java.util.ArrayDeque
import java.util.UUID

// Serialized GATT client for the SulpogPlus config service. All BLE ops go through one queue:
// each waits for its completion callback before the next starts (Android BLE requires this).
@SuppressLint("MissingPermission")
class BleClient(private val appContext: Context) {

    companion object {
        private const val TAG = "SulpogBle"
        val SETUP_NAMES = setOf("SulpogPlus-Setup", "Pokemon GO Plus")
    }

    // Callbacks set by the ViewModel; all delivered on the main thread.
    var onScan: (device: BluetoothDevice, name: String) -> Unit = { _, _ -> }
    var onConnected: () -> Unit = {}
    var onDisconnected: () -> Unit = {}
    var onReady: () -> Unit = {}
    var onStatus: (ByteArray) -> Unit = {}
    var onSettings: (ByteArray) -> Unit = {}
    var onStats: (ByteArray) -> Unit = {}
    var onInfo: (String) -> Unit = {}
    var onError: (String) -> Unit = {}
    var onOtaProgress: (sent: Int, total: Int) -> Unit = { _, _ -> }
    var onOtaDone: (ok: Boolean) -> Unit = {}

    private val main = Handler(Looper.getMainLooper())
    private val btManager by lazy { appContext.getSystemService(BluetoothManager::class.java) }
    private val scanner get() = btManager.adapter?.bluetoothLeScanner

    private var gatt: BluetoothGatt? = null
    private var mtu = 23
    private var scanning = false

    private fun post(block: () -> Unit) = main.post(block)

    // ---- scanning ----
    private val scanCb = object : ScanCallback() {
        override fun onScanResult(callbackType: Int, result: ScanResult) {
            val name = result.scanRecord?.deviceName ?: result.device.name ?: return
            if (name in SETUP_NAMES) {
                post { onScan(result.device, name) }
            }
        }

        override fun onScanFailed(errorCode: Int) {
            post { onError("Scan failed ($errorCode)") }
        }
    }

    fun startScan() {
        val s = scanner ?: run { onError("Bluetooth is off"); return }
        if (scanning) return
        scanning = true
        val settings = ScanSettings.Builder()
            .setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY)
            .build()
        s.startScan(null, settings, scanCb)
    }

    fun stopScan() {
        if (!scanning) return
        scanning = false
        scanner?.stopScan(scanCb)
    }

    // ---- connection ----
    fun connect(device: BluetoothDevice) {
        stopScan()
        close()
        gatt = device.connectGatt(appContext, false, gattCb, BluetoothDevice.TRANSPORT_LE)
    }

    fun disconnect() {
        gatt?.disconnect()
    }

    private fun close() {
        gatt?.close()
        gatt = null
        queue.clear()
        opInFlight = false
    }

    // ---- operation queue ----
    private sealed class Op {
        data class Read(val uuid: UUID) : Op()
        data class Write(val uuid: UUID, val value: ByteArray, val noResponse: Boolean) : Op()
        data class Notify(val uuid: UUID, val enable: Boolean) : Op()
    }

    private val queue = ArrayDeque<Op>()
    private var opInFlight = false

    private fun enqueue(op: Op) {
        synchronized(queue) {
            queue.add(op)
            if (!opInFlight) next()
        }
    }

    private fun next() {
        synchronized(queue) {
            if (opInFlight) return
            val op = queue.poll() ?: return
            opInFlight = true
            val g = gatt ?: run { opInFlight = false; return }
            when (op) {
                is Op.Read -> {
                    val c = char(op.uuid) ?: return failOp("read: missing ${op.uuid}")
                    g.readCharacteristic(c)
                }
                is Op.Write -> {
                    val c = char(op.uuid) ?: return failOp("write: missing ${op.uuid}")
                    writeChar(g, c, op.value, op.noResponse)
                }
                is Op.Notify -> {
                    val c = char(op.uuid) ?: return failOp("notify: missing ${op.uuid}")
                    g.setCharacteristicNotification(c, op.enable)
                    val cccd = c.getDescriptor(ConfigUuids.CCCD) ?: return opDone()
                    val v = if (op.enable) BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                    else BluetoothGattDescriptor.DISABLE_NOTIFICATION_VALUE
                    writeDescriptor(g, cccd, v)
                }
            }
        }
    }

    private fun opDone() {
        synchronized(queue) { opInFlight = false }
        next()
    }

    private fun failOp(msg: String) {
        Log.w(TAG, msg)
        post { onError(msg) }
        opDone()
    }

    private fun char(uuid: UUID): BluetoothGattCharacteristic? =
        gatt?.getService(ConfigUuids.SERVICE)?.getCharacteristic(uuid)

    @Suppress("DEPRECATION")
    private fun writeChar(g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray, noResp: Boolean) {
        val type = if (noResp) BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
        else BluetoothGattCharacteristic.WRITE_TYPE_DEFAULT
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeCharacteristic(c, value, type)
        } else {
            c.writeType = type
            c.value = value
            g.writeCharacteristic(c)
        }
    }

    @Suppress("DEPRECATION")
    private fun writeDescriptor(g: BluetoothGatt, d: BluetoothGattDescriptor, value: ByteArray) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            g.writeDescriptor(d, value)
        } else {
            d.value = value
            g.writeDescriptor(d)
        }
    }

    // ---- GATT callback ----
    private val gattCb = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(g: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothGatt.STATE_CONNECTED) {
                post { onConnected() }
                g.requestMtu(517)
            } else if (newState == BluetoothGatt.STATE_DISCONNECTED) {
                close()
                post { onDisconnected() }
            }
        }

        override fun onMtuChanged(g: BluetoothGatt, newMtu: Int, status: Int) {
            mtu = if (status == BluetoothGatt.GATT_SUCCESS) newMtu else 23
            g.discoverServices()
        }

        override fun onServicesDiscovered(g: BluetoothGatt, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS || g.getService(ConfigUuids.SERVICE) == null) {
                post { onError("Config service not found") }
                return
            }
            post { onReady() }
        }

        // API 33+ read
        override fun onCharacteristicRead(
            g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray, status: Int,
        ) {
            deliver(c.uuid, value)
            opDone()
        }

        @Deprecated("Deprecated in API 33")
        @Suppress("DEPRECATION")
        override fun onCharacteristicRead(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
                deliver(c.uuid, c.value ?: ByteArray(0))
                opDone()
            }
        }

        override fun onCharacteristicWrite(g: BluetoothGatt, c: BluetoothGattCharacteristic, status: Int) {
            if (status != BluetoothGatt.GATT_SUCCESS) {
                post { onError("Write failed on ${c.uuid} ($status)") }
            }
            opDone()
        }

        override fun onDescriptorWrite(g: BluetoothGatt, d: BluetoothGattDescriptor, status: Int) {
            opDone()
        }

        // API 33+ notify
        override fun onCharacteristicChanged(
            g: BluetoothGatt, c: BluetoothGattCharacteristic, value: ByteArray,
        ) {
            deliver(c.uuid, value)
        }

        @Deprecated("Deprecated in API 33")
        @Suppress("DEPRECATION")
        override fun onCharacteristicChanged(g: BluetoothGatt, c: BluetoothGattCharacteristic) {
            if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) {
                deliver(c.uuid, c.value ?: ByteArray(0))
            }
        }
    }

    private fun deliver(uuid: UUID, value: ByteArray) {
        val copy = value.copyOf()
        post {
            when (uuid) {
                ConfigUuids.STATUS -> onStatus(copy)
                ConfigUuids.SETTINGS -> onSettings(copy)
                ConfigUuids.STATS -> onStats(copy)
            }
        }
    }

    // ---- high-level actions ----
    fun subscribeAll() {
        enqueue(Op.Notify(ConfigUuids.STATUS, true))
        enqueue(Op.Notify(ConfigUuids.STATS, true))
        enqueue(Op.Read(ConfigUuids.STATUS))
        enqueue(Op.Read(ConfigUuids.SETTINGS))
        enqueue(Op.Read(ConfigUuids.STATS))
    }

    fun refresh() {
        enqueue(Op.Read(ConfigUuids.STATUS))
        enqueue(Op.Read(ConfigUuids.SETTINGS))
        enqueue(Op.Read(ConfigUuids.STATS))
    }

    fun provision(payload: ByteArray) = enqueue(Op.Write(ConfigUuids.PROVISION, payload, false))

    fun writeSettings(value: ByteArray) {
        enqueue(Op.Write(ConfigUuids.SETTINGS, value, false))
        enqueue(Op.Read(ConfigUuids.SETTINGS))
    }

    // ---- OTA ----
    fun uploadFirmware(bin: ByteArray) {
        val chunk = (mtu - 3).coerceAtLeast(20)
        onInfo("OTA: ${bin.size} bytes, chunk $chunk")
        enqueue(Op.Write(ConfigUuids.OTA_CTRL, byteArrayOf(0x01), false))  // begin
        var off = 0
        while (off < bin.size) {
            val end = minOf(off + chunk, bin.size)
            val piece = bin.copyOfRange(off, end)
            val sentSoFar = end
            enqueue(Op.Write(ConfigUuids.OTA_DATA, piece, true))
            off = end
            post { onOtaProgress(sentSoFar, bin.size) }
        }
        enqueue(Op.Write(ConfigUuids.OTA_CTRL, byteArrayOf(0x02), false))  // commit + reboot
        post { onOtaDone(true) }
    }

    fun otaAbort() = enqueue(Op.Write(ConfigUuids.OTA_CTRL, byteArrayOf(0x03), false))
}
