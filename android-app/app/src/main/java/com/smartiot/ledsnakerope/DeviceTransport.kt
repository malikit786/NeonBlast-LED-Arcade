package com.smartiot.ledsnakerope

import android.annotation.SuppressLint
import android.bluetooth.*
import android.bluetooth.le.ScanCallback
import android.bluetooth.le.ScanFilter
import android.bluetooth.le.ScanResult
import android.bluetooth.le.ScanSettings
import android.content.Context
import android.graphics.Color
import android.net.nsd.NsdManager
import android.net.nsd.NsdServiceInfo
import android.os.Build
import android.os.Handler
import android.os.Looper
import android.os.ParcelUuid
import org.json.JSONArray
import org.json.JSONObject
import java.io.BufferedReader
import java.io.InputStreamReader
import java.io.OutputStreamWriter
import java.net.HttpURLConnection
import java.net.URL
import java.util.UUID
import java.util.concurrent.Executors

class DeviceTransport(
    private val context: Context,
    private val onConnectionChanged: (mode: String, detail: String, connected: Boolean) -> Unit,
    private val onStatusUpdate: (GameStatus) -> Unit,
    private val onConfigLoaded: (GameConfig) -> Unit,
    private val onToast: (String) -> Unit
) {
    companion object {
        val BLE_SVC_UUID: UUID = UUID.fromString("6e400001-b5a3-f393-e0a9-e50e24dcca9e")
        val BLE_RX_UUID: UUID = UUID.fromString("6e400002-b5a3-f393-e0a9-e50e24dcca9e")
        val BLE_TX_UUID: UUID = UUID.fromString("6e400003-b5a3-f393-e0a9-e50e24dcca9e")
        val CCCD_UUID: UUID = UUID.fromString("00002902-0000-1000-8000-00805f9b34fb")
    }

    private val mainHandler = Handler(Looper.getMainLooper())
    private val ioExec = Executors.newCachedThreadPool()

    // WiFi state
    @Volatile var wifiHost: String = ""
    @Volatile var wifiConnected: Boolean = false
    private var pollRunnable: Runnable? = null

    // BLE state
    private var bluetoothGatt: BluetoothGatt? = null
    private var rxChar: BluetoothGattCharacteristic? = null
    @Volatile var bleConnected: Boolean = false
    private var scanning = false
    private var scanCallback: ScanCallback? = null

    // NSD auto-discover
    private var nsdManager: NsdManager? = null
    private var discoveryListener: NsdManager.DiscoveryListener? = null

    fun isConnected(): Boolean = bleConnected || wifiConnected

    // ==================== WIFI CONNECTION ====================
    fun connectWifi(hostInput: String) {
        val clean = hostInput.trim()
            .removePrefix("http://")
            .removePrefix("https://")
            .trimEnd('/')
        if (clean.isEmpty()) {
            onToast("Please enter ESP32 IP (e.g. 192.168.0.110)")
            return
        }
        disconnectBle()
        wifiHost = clean
        wifiConnected = false
        notifyConn("WiFi", "Connecting $clean...", false)

        ioExec.execute {
            try {
                val cfgJson = httpGet("http://$clean/api/config")
                val cfg = parseHttpConfig(JSONObject(cfgJson))
                wifiConnected = true
                mainHandler.post {
                    onConfigLoaded(cfg)
                    notifyConn("WiFi", clean, true)
                    startWifiPolling()
                }
            } catch (e: Exception) {
                wifiConnected = false
                mainHandler.post {
                    notifyConn("Offline", "WiFi failed", false)
                    onToast("Could not reach $clean")
                }
            }
        }
    }

    fun startWifiAutoDiscover(onFoundIp: (String) -> Unit) {
        stopWifiAutoDiscover()
        try {
            val mgr = context.getSystemService(Context.NSD_SERVICE) as NsdManager
            nsdManager = mgr
            val listener = object : NsdManager.DiscoveryListener {
                override fun onDiscoveryStarted(regType: String) {}
                override fun onServiceFound(service: NsdServiceInfo) {
                    val sn = service.serviceName.lowercase()
                    if (sn.contains("neonblast") || sn.contains("ledsnake")) {
                        mgr.resolveService(service, object : NsdManager.ResolveListener {
                            override fun onResolveFailed(s: NsdServiceInfo, err: Int) {}
                            override fun onServiceResolved(s: NsdServiceInfo) {
                                val ip = s.host?.hostAddress ?: return
                                mainHandler.post {
                                    stopWifiAutoDiscover()
                                    onFoundIp(ip)
                                }
                            }
                        })
                    }
                }
                override fun onServiceLost(service: NsdServiceInfo) {}
                override fun onDiscoveryStopped(serviceType: String) {}
                override fun onStartDiscoveryFailed(serviceType: String, err: Int) { stopWifiAutoDiscover() }
                override fun onStopDiscoveryFailed(serviceType: String, err: Int) {}
            }
            discoveryListener = listener
            mgr.discoverServices("_http._tcp.", NsdManager.PROTOCOL_DNS_SD, listener)
            mainHandler.postDelayed({ stopWifiAutoDiscover() }, 7000)
        } catch (_: Exception) {
            onToast("Auto-discover unavailable on this device")
        }
    }

    fun stopWifiAutoDiscover() {
        try {
            discoveryListener?.let { nsdManager?.stopServiceDiscovery(it) }
        } catch (_: Exception) {}
        discoveryListener = null
    }

    private fun startWifiPolling() {
        stopWifiPolling()
        val r = object : Runnable {
            override fun run() {
                if (!wifiConnected || wifiHost.isEmpty()) return
                ioExec.execute {
                    try {
                        val txt = httpGet("http://$wifiHost/api/status")
                        val st = parseHttpStatus(JSONObject(txt))
                        mainHandler.post { onStatusUpdate(st) }
                    } catch (_: Exception) {
                        // Keep polling silently on transient drop
                    }
                }
                mainHandler.postDelayed(this, 180)
            }
        }
        pollRunnable = r
        mainHandler.post(r)
    }

    private fun stopWifiPolling() {
        pollRunnable?.let { mainHandler.removeCallbacks(it) }
        pollRunnable = null
    }

    fun disconnectWifi() {
        stopWifiPolling()
        wifiConnected = false
    }

    // ==================== BLE CONNECTION ====================
    @SuppressLint("MissingPermission")
    fun scanAndConnectBle() {
        val btMgr = context.getSystemService(Context.BLUETOOTH_SERVICE) as? BluetoothManager
        val adapter = btMgr?.adapter
        if (adapter == null || !adapter.isEnabled) {
            onToast("Please turn ON Bluetooth first!")
            return
        }
        disconnectWifi()
        disconnectBle()
        notifyConn("BLE", "Scanning NeonBlast-BLE...", false)

        val scanner = adapter.bluetoothLeScanner ?: run {
            onToast("BLE Scanner unavailable")
            return
        }

        val cb = object : ScanCallback() {
            override fun onScanResult(callbackType: Int, result: ScanResult) {
                val dev = result.device ?: return
                val name = dev.name ?: result.scanRecord?.deviceName ?: ""
                if (name.contains("NeonBlast", ignoreCase = true) ||
                    name.contains("LEDSnake", ignoreCase = true) ||
                    result.scanRecord?.serviceUuids?.any { it.uuid == BLE_SVC_UUID } == true
                ) {
                    stopBleScan(scanner)
                    mainHandler.post { notifyConn("BLE", "Connecting $name...", false) }
                    connectGatt(dev)
                }
            }

            override fun onScanFailed(errorCode: Int) {
                scanning = false
                mainHandler.post {
                    notifyConn("Offline", "BLE scan error $errorCode", false)
                    onToast("BLE Scan failed ($errorCode)")
                }
            }
        }
        scanCallback = cb
        scanning = true
        val filters = listOf(ScanFilter.Builder().setServiceUuid(ParcelUuid(BLE_SVC_UUID)).build())
        val settings = ScanSettings.Builder().setScanMode(ScanSettings.SCAN_MODE_LOW_LATENCY).build()
        try {
            scanner.startScan(filters, settings, cb)
        } catch (_: Exception) {
            scanner.startScan(cb)
        }

        mainHandler.postDelayed({
            if (scanning && !bleConnected) {
                stopBleScan(scanner)
                notifyConn("Offline", "NeonBlast-BLE not found", false)
                onToast("NeonBlast-BLE not found — check ESP32 power!")
            }
        }, 9000)
    }

    @SuppressLint("MissingPermission")
    private fun stopBleScan(scanner: android.bluetooth.le.BluetoothLeScanner?) {
        if (!scanning) return
        scanning = false
        try { scanCallback?.let { scanner?.stopScan(it) } } catch (_: Exception) {}
        scanCallback = null
    }

    @SuppressLint("MissingPermission")
    private fun connectGatt(device: BluetoothDevice) {
        bluetoothGatt = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.M) {
            device.connectGatt(context, false, gattCallback, BluetoothDevice.TRANSPORT_LE)
        } else {
            device.connectGatt(context, false, gattCallback)
        }
    }

    @SuppressLint("MissingPermission")
    private val gattCallback = object : BluetoothGattCallback() {
        override fun onConnectionStateChange(gatt: BluetoothGatt, status: Int, newState: Int) {
            if (newState == BluetoothProfile.STATE_CONNECTED) {
                gatt.requestMtu(256)
            } else if (newState == BluetoothProfile.STATE_DISCONNECTED) {
                bleConnected = false
                rxChar = null
                mainHandler.post { notifyConn("Offline", "BLE Disconnected", false) }
                try { gatt.close() } catch (_: Exception) {}
            }
        }

        override fun onMtuChanged(gatt: BluetoothGatt, mtu: Int, status: Int) {
            gatt.discoverServices()
        }

        override fun onServicesDiscovered(gatt: BluetoothGatt, status: Int) {
            val svc = gatt.getService(BLE_SVC_UUID)
            if (svc == null) {
                mainHandler.post { onToast("BLE Service not found on device") }
                gatt.disconnect()
                return
            }
            rxChar = svc.getCharacteristic(BLE_RX_UUID)
            val txChar = svc.getCharacteristic(BLE_TX_UUID)
            if (txChar != null) {
                gatt.setCharacteristicNotification(txChar, true)
                val desc = txChar.getDescriptor(CCCD_UUID)
                if (desc != null) {
                    if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                        gatt.writeDescriptor(desc, BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE)
                    } else {
                        @Suppress("DEPRECATION")
                        desc.value = BluetoothGattDescriptor.ENABLE_NOTIFICATION_VALUE
                        @Suppress("DEPRECATION")
                        gatt.writeDescriptor(desc)
                    }
                }
            }
            bleConnected = true
            mainHandler.post {
                notifyConn("BLE", "NeonBlast-BLE", true)
                mainHandler.postDelayed({ sendBleCommand("CFG") }, 250)
            }
        }

        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic,
            value: ByteArray
        ) {
            handleBleIncoming(String(value, Charsets.UTF_8))
        }

        @Deprecated("Deprecated in Android 13")
        override fun onCharacteristicChanged(
            gatt: BluetoothGatt,
            characteristic: BluetoothGattCharacteristic
        ) {
            @Suppress("DEPRECATION")
            val bytes = characteristic.value ?: return
            handleBleIncoming(String(bytes, Charsets.UTF_8))
        }
    }

    private fun handleBleIncoming(msg: String) {
        try {
            if (msg.startsWith("ST:")) {
                val j = JSONObject(msg.substring(3))
                val hexStrip = j.optString("st", "")
                val pix = mutableListOf<Int>()
                var i = 0
                while (i + 6 <= hexStrip.length) {
                    val col = try { Color.parseColor("#" + hexStrip.substring(i, i + 6)) } catch (_: Exception) { 0x181E2E }
                    pix.add(col)
                    i += 6
                }
                val st = GameStatus(
                    state = j.optString("s", "IDLE"),
                    wave = j.optInt("w", 1),
                    endless = j.optInt("em", 0) == 1,
                    score = j.optInt("sc", 0),
                    best = j.optInt("bs", 0),
                    left = j.optInt("lf", 0),
                    eventType = j.optString("ev", "NONE"),
                    eventSeq = j.optLong("es", 0L),
                    strip = pix
                )
                mainHandler.post { onStatusUpdate(st) }
            } else if (msg.startsWith("CFG:")) {
                val j = JSONObject(msg.substring(4))
                val cfg = GameConfig(
                    numColors = j.optInt("n", 3),
                    ledCount = j.optInt("lc", 60),
                    brightness = j.optInt("br", 150),
                    reverseStrip = j.optInt("rv", 0),
                    endlessMode = j.optInt("em", 0),
                    startLen = j.optInt("sl", 12),
                    stepMs = j.optInt("sm", 240),
                    missPenalty = j.optInt("mp", 1),
                    powerUps = j.optInt("pu", 1)
                )
                val arr = j.optJSONArray("c")
                if (arr != null) {
                    for (idx in 0 until minOf(arr.length(), 5)) {
                        val o = arr.getJSONObject(idx)
                        cfg.colors[idx].name = o.optString("n", cfg.colors[idx].name)
                        cfg.colors[idx].hex = o.optString("h", cfg.colors[idx].hex)
                    }
                }
                mainHandler.post { onConfigLoaded(cfg) }
            }
        } catch (_: Exception) {}
    }

    @SuppressLint("MissingPermission")
    private fun sendBleCommand(text: String) {
        val gatt = bluetoothGatt ?: return
        val ch = rxChar ?: return
        if (!bleConnected) return
        val bytes = text.toByteArray(Charsets.UTF_8)
        try {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
                gatt.writeCharacteristic(ch, bytes, BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE)
            } else {
                @Suppress("DEPRECATION")
                ch.writeType = BluetoothGattCharacteristic.WRITE_TYPE_NO_RESPONSE
                @Suppress("DEPRECATION")
                ch.value = bytes
                @Suppress("DEPRECATION")
                gatt.writeCharacteristic(ch)
            }
        } catch (_: Exception) {}
    }

    @SuppressLint("MissingPermission")
    fun disconnectBle() {
        bleConnected = false
        rxChar = null
        try { bluetoothGatt?.disconnect() } catch (_: Exception) {}
        try { bluetoothGatt?.close() } catch (_: Exception) {}
        bluetoothGatt = null
    }

    // ==================== UNIFIED GAME COMMANDS ====================
    fun sendButtonPress(colorIndex: Int) {
        if (bleConnected) {
            sendBleCommand("P:$colorIndex")
        } else if (wifiConnected) {
            ioExec.execute {
                try { httpPost("http://$wifiHost/api/cmd?a=press&c=$colorIndex", "") } catch (_: Exception) {}
            }
        }
    }

    fun sendStart() {
        if (bleConnected) {
            sendBleCommand("START")
        } else if (wifiConnected) {
            ioExec.execute {
                try { httpPost("http://$wifiHost/api/cmd?a=start", "") } catch (_: Exception) {}
            }
        }
    }

    fun sendTestStrip() {
        if (bleConnected) {
            sendBleCommand("TEST")
        } else if (wifiConnected) {
            ioExec.execute {
                try { httpPost("http://$wifiHost/api/cmd?a=test", "") } catch (_: Exception) {}
            }
        }
    }

    fun sendFlash(hex: String) {
        val clean = hex.removePrefix("#")
        if (bleConnected) {
            sendBleCommand("FLASH:$clean")
        } else if (wifiConnected) {
            ioExec.execute {
                try { httpPost("http://$wifiHost/api/cmd?a=flash&hex=$clean", "") } catch (_: Exception) {}
            }
        }
    }

    fun saveConfig(cfg: GameConfig, onDone: (Boolean) -> Unit) {
        if (bleConnected) {
            val arr = JSONArray()
            for (i in 0 until 5) {
                arr.put(JSONObject().put("n", cfg.colors[i].name).put("h", cfg.colors[i].hex))
            }
            val j = JSONObject()
                .put("n", cfg.numColors)
                .put("lc", cfg.ledCount)
                .put("br", cfg.brightness)
                .put("rv", cfg.reverseStrip)
                .put("em", cfg.endlessMode)
                .put("sl", cfg.startLen)
                .put("sm", cfg.stepMs)
                .put("mp", cfg.missPenalty)
                .put("pu", cfg.powerUps)
                .put("c", arr)
            sendBleCommand("SET:$j")
            mainHandler.post { onDone(true) }
        } else if (wifiConnected) {
            ioExec.execute {
                try {
                    val arr = JSONArray()
                    for (i in 0 until 5) {
                        arr.put(
                            JSONObject()
                                .put("name", cfg.colors[i].name)
                                .put("hex", cfg.colors[i].hex)
                                .put("pin", cfg.colors[i].pin)
                        )
                    }
                    val body = JSONObject()
                        .put("numColors", cfg.numColors)
                        .put("btnActiveLow", 1)
                        .put("ledPin", cfg.ledPin)
                        .put("ledCount", cfg.ledCount)
                        .put("colorOrder", cfg.colorOrder)
                        .put("reverseStrip", cfg.reverseStrip)
                        .put("brightness", cfg.brightness)
                        .put("buzzerPin", cfg.buzzerPin)
                        .put("endlessMode", cfg.endlessMode)
                        .put("startLen", cfg.startLen)
                        .put("stepMs", cfg.stepMs)
                        .put("missPenalty", cfg.missPenalty)
                        .put("powerUps", cfg.powerUps)
                        .put("colors", arr)
                        .toString()
                    val resp = httpPost("http://$wifiHost/api/config", body)
                    val ok = JSONObject(resp).optBoolean("ok", false)
                    mainHandler.post { onDone(ok) }
                } catch (_: Exception) {
                    mainHandler.post { onDone(false) }
                }
            }
        } else {
            onDone(false)
        }
    }

    fun release() {
        stopWifiAutoDiscover()
        disconnectWifi()
        disconnectBle()
        ioExec.shutdownNow()
    }

    // ==================== HTTP HELPERS ====================
    private fun httpGet(urlStr: String): String {
        val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
            requestMethod = "GET"
            connectTimeout = 2500
            readTimeout = 2500
        }
        return try {
            BufferedReader(InputStreamReader(conn.inputStream)).use { it.readText() }
        } finally {
            conn.disconnect()
        }
    }

    private fun httpPost(urlStr: String, body: String): String {
        val conn = (URL(urlStr).openConnection() as HttpURLConnection).apply {
            requestMethod = "POST"
            connectTimeout = 2000
            readTimeout = 2000
            doOutput = true
            setRequestProperty("Content-Type", "application/json")
        }
        return try {
            OutputStreamWriter(conn.outputStream).use { it.write(body) }
            BufferedReader(InputStreamReader(conn.inputStream)).use { it.readText() }
        } finally {
            conn.disconnect()
        }
    }

    private fun parseHttpConfig(j: JSONObject): GameConfig {
        val cfg = GameConfig(
            numColors = j.optInt("numColors", 3),
            ledCount = j.optInt("ledCount", 60),
            brightness = j.optInt("brightness", 150),
            reverseStrip = j.optInt("reverseStrip", 0),
            endlessMode = j.optInt("endlessMode", 0),
            startLen = j.optInt("startLen", 12),
            stepMs = j.optInt("stepMs", 240),
            missPenalty = j.optInt("missPenalty", 1),
            powerUps = j.optInt("powerUps", 1),
            ledPin = j.optInt("ledPin", 4),
            colorOrder = j.optInt("colorOrder", 0),
            buzzerPin = j.optInt("buzzerPin", 5)
        )
        val arr = j.optJSONArray("colors")
        if (arr != null) {
            for (i in 0 until minOf(arr.length(), 5)) {
                val o = arr.getJSONObject(i)
                cfg.colors[i].name = o.optString("name", cfg.colors[i].name)
                cfg.colors[i].hex = o.optString("hex", cfg.colors[i].hex)
                cfg.colors[i].pin = o.optInt("pin", cfg.colors[i].pin)
            }
        }
        return cfg
    }

    private fun parseHttpStatus(j: JSONObject): GameStatus {
        val pix = mutableListOf<Int>()
        val arr = j.optJSONArray("strip")
        if (arr != null) {
            for (i in 0 until arr.length()) {
                val hx = arr.optString(i, "#181E2E")
                pix.add(try { Color.parseColor(hx) } catch (_: Exception) { 0x181E2E })
            }
        }
        return GameStatus(
            state = j.optString("state", "IDLE"),
            wave = j.optInt("wave", 1),
            endless = j.optInt("endless", 0) == 1,
            score = j.optInt("score", 0),
            best = j.optInt("best", 0),
            left = j.optInt("left", 0),
            eventType = j.optString("ev", "NONE"),
            eventSeq = j.optLong("es", 0L),
            strip = pix
        )
    }

    private fun notifyConn(mode: String, detail: String, connected: Boolean) {
        onConnectionChanged(mode, detail, connected)
    }
}
