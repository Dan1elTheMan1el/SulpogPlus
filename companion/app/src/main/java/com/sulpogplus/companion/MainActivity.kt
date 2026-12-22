package com.sulpogplus.companion

import android.Manifest
import android.annotation.SuppressLint
import android.os.Build
import android.os.Bundle
import androidx.activity.ComponentActivity
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.activity.viewModels
import androidx.compose.foundation.layout.*
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.*
import androidx.compose.runtime.*
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.unit.dp
import com.sulpogplus.companion.model.CatchMode
import com.sulpogplus.companion.model.Settings

class MainActivity : ComponentActivity() {

    private val vm: CompanionViewModel by viewModels()

    private fun requiredPermissions(): Array<String> =
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
            arrayOf(Manifest.permission.BLUETOOTH_SCAN, Manifest.permission.BLUETOOTH_CONNECT)
        } else {
            arrayOf(Manifest.permission.ACCESS_FINE_LOCATION)
        }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            MaterialTheme(colorScheme = darkColorScheme()) {
                var granted by remember {
                    mutableStateOf(requiredPermissions().all {
                        checkSelfPermission(it) == android.content.pm.PackageManager.PERMISSION_GRANTED
                    })
                }
                val permLauncher = rememberLauncherForActivityResult(
                    ActivityResultContracts.RequestMultiplePermissions()
                ) { result -> granted = result.values.all { it } }

                if (!granted) {
                    PermissionGate { permLauncher.launch(requiredPermissions()) }
                } else {
                    AppScreen(vm, readFile = { uri ->
                        contentResolver.openInputStream(uri)?.use { it.readBytes() } ?: ByteArray(0)
                    })
                }
            }
        }
    }
}

@Composable
private fun PermissionGate(onRequest: () -> Unit) {
    Surface(Modifier.fillMaxSize()) {
        Column(
            Modifier.fillMaxSize().padding(24.dp),
            verticalArrangement = Arrangement.Center,
            horizontalAlignment = Alignment.CenterHorizontally,
        ) {
            Text("SulpogPlus needs Bluetooth permission to find your device.")
            Spacer(Modifier.height(16.dp))
            Button(onClick = onRequest) { Text("Grant Bluetooth access") }
        }
    }
}

@OptIn(ExperimentalMaterial3Api::class)
@SuppressLint("MissingPermission")
@Composable
private fun AppScreen(vm: CompanionViewModel, readFile: (android.net.Uri) -> ByteArray) {
    val tabs = listOf("Device", "Keys", "Settings", "Update")
    var tab by remember { mutableIntStateOf(0) }
    val snackbar = remember { SnackbarHostState() }

    LaunchedEffect(vm.message) {
        vm.message?.let { snackbar.showSnackbar(it); vm.message = null }
    }

    Scaffold(
        topBar = { TopAppBar(title = { Text("SulpogPlus") }) },
        snackbarHost = { SnackbarHost(snackbar) },
    ) { pad ->
        Column(Modifier.padding(pad).fillMaxSize()) {
            TabRow(selectedTabIndex = tab) {
                tabs.forEachIndexed { i, t ->
                    Tab(selected = tab == i, onClick = { tab = i }, text = { Text(t) })
                }
            }
            Box(Modifier.fillMaxSize().padding(16.dp)) {
                when (tab) {
                    0 -> DeviceTab(vm)
                    1 -> KeysTab(vm)
                    2 -> SettingsTab(vm)
                    3 -> UpdateTab(vm, readFile)
                }
            }
        }
    }
}

@SuppressLint("MissingPermission")
@Composable
private fun DeviceTab(vm: CompanionViewModel) {
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        Text("Connection: ${vm.conn}", style = MaterialTheme.typography.titleMedium)
        Spacer(Modifier.height(8.dp))

        when (vm.conn) {
            ConnState.READY, ConnState.CONNECTED -> {
                vm.status?.let { s ->
                    Text("State: ${s.modeLabel}")
                    Text("Provisioned: ${if (s.provisioned) "yes" else "no"}")
                    Text("Firmware: v${s.verMajor}.${s.verMinor}")
                    Text("OTA: ${s.otaLabel}")
                }
                Spacer(Modifier.height(8.dp))
                vm.stats?.let { st ->
                    Text("Session", style = MaterialTheme.typography.titleSmall)
                    Text("Caught ${st.sessionCaught}  Spins ${st.sessionSpins}  Fled ${st.sessionFled}")
                    Spacer(Modifier.height(4.dp))
                    Text("Lifetime", style = MaterialTheme.typography.titleSmall)
                    Text("Caught ${st.lifeCaught}  Spins ${st.lifeSpins}  Fled ${st.lifeFled}")
                }
                Spacer(Modifier.height(12.dp))
                Row {
                    Button(onClick = { vm.refresh() }) { Text("Refresh") }
                    Spacer(Modifier.width(8.dp))
                    OutlinedButton(onClick = { vm.disconnect() }) { Text("Disconnect") }
                }
            }
            else -> {
                Row {
                    Button(onClick = { vm.startScan() }) { Text("Scan") }
                    Spacer(Modifier.width(8.dp))
                    OutlinedButton(onClick = { vm.stopScan() }) { Text("Stop") }
                }
                Spacer(Modifier.height(8.dp))
                if (vm.devices.isEmpty()) {
                    Text("No devices yet. Put the board in range and scan.")
                }
                vm.devices.forEach { (device, name) ->
                    ListItem(
                        headlineContent = { Text(name) },
                        supportingContent = { Text(device.address) },
                        trailingContent = {
                            Button(onClick = { vm.connect(device) }) { Text("Connect") }
                        },
                    )
                    HorizontalDivider()
                }
            }
        }
    }
}

@Composable
private fun KeysTab(vm: CompanionViewModel) {
    var mac by remember { mutableStateOf("") }
    var key by remember { mutableStateOf("") }
    var blob by remember { mutableStateOf("") }
    var error by remember { mutableStateOf<String?>(null) }
    val ready = vm.conn == ConnState.READY

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        Text("Upload your Go Plus keys once. They are stored on the device.")
        Spacer(Modifier.height(8.dp))
        OutlinedTextField(mac, { mac = it }, label = { Text("MAC (98:B6:E9:16:1D:29)") },
            singleLine = true, modifier = Modifier.fillMaxWidth())
        OutlinedTextField(key, { key = it }, label = { Text("Device key (32 hex chars)") },
            modifier = Modifier.fillMaxWidth())
        OutlinedTextField(blob, { blob = it }, label = { Text("Blob (512 hex chars)") },
            modifier = Modifier.fillMaxWidth())
        error?.let { Text(it, color = MaterialTheme.colorScheme.error) }
        Spacer(Modifier.height(8.dp))
        Button(
            enabled = ready,
            onClick = { error = vm.provision(mac, key, blob) },
        ) { Text(if (ready) "Upload keys" else "Connect first") }
    }
}

@Composable
private fun SettingsTab(vm: CompanionViewModel) {
    val s = vm.settings
    if (vm.conn != ConnState.READY || s == null) {
        Text("Connect to a device to edit settings.")
        return
    }
    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        Text("Catch mode", style = MaterialTheme.typography.titleSmall)
        CatchMode.entries.forEach { m ->
            Row(verticalAlignment = Alignment.CenterVertically) {
                RadioButton(selected = s.catchMode == m, onClick = {
                    vm.applySettings(s.copy(catchMode = m))
                })
                Text(m.label)
            }
        }
        Spacer(Modifier.height(8.dp))
        var screen by remember(s.screenTimeoutS) { mutableFloatStateOf(s.screenTimeoutS.toFloat()) }
        Text("Screen timeout: ${screen.toInt()}s")
        Slider(
            value = screen, valueRange = 3f..30f,
            onValueChange = { screen = it },
            onValueChangeFinished = { vm.applySettings(s.copy(screenTimeoutS = screen.toInt())) },
        )
        var sleep by remember(s.sleepMin) { mutableFloatStateOf(s.sleepMin.toFloat()) }
        Text("Deep sleep after: ${if (sleep.toInt() == 0) "never" else "${sleep.toInt()} min"} (battery only)")
        Slider(
            value = sleep, valueRange = 0f..30f,
            onValueChange = { sleep = it },
            onValueChangeFinished = { vm.applySettings(s.copy(sleepMin = sleep.toInt())) },
        )
        Row(verticalAlignment = Alignment.CenterVertically) {
            Switch(checked = s.newAlert, onCheckedChange = { vm.applySettings(s.copy(newAlert = it)) })
            Spacer(Modifier.width(8.dp))
            Text("Flash screen for a skipped new Pokémon")
        }
    }
}

@Composable
private fun UpdateTab(vm: CompanionViewModel, readFile: (android.net.Uri) -> ByteArray) {
    val ready = vm.conn == ConnState.READY
    var picked by remember { mutableStateOf<ByteArray?>(null) }
    var pickedName by remember { mutableStateOf("") }
    val picker = rememberLauncherForActivityResult(ActivityResultContracts.GetContent()) { uri ->
        if (uri != null) {
            picked = readFile(uri)
            pickedName = uri.lastPathSegment ?: "firmware.bin"
        }
    }

    Column(Modifier.fillMaxSize().verticalScroll(rememberScrollState())) {
        Text("Hold the left button on the board (~3s) to arm OTA, then send the .bin.")
        Spacer(Modifier.height(8.dp))
        Button(onClick = { picker.launch("*/*") }) { Text("Pick firmware .bin") }
        picked?.let { Text("Selected $pickedName (${it.size} bytes)") }
        Spacer(Modifier.height(8.dp))
        Button(
            enabled = ready && picked != null && !vm.otaRunning,
            onClick = { picked?.let { vm.uploadFirmware(it) } },
        ) { Text("Send firmware") }

        if (vm.otaRunning && vm.otaTotal > 0) {
            Spacer(Modifier.height(12.dp))
            LinearProgressIndicator(
                progress = { vm.otaSent.toFloat() / vm.otaTotal },
                modifier = Modifier.fillMaxWidth(),
            )
            Text("${vm.otaSent} / ${vm.otaTotal} bytes")
        }
    }
}
