#include "SmartUpsApp.h"

// FreeRTOS Task Entry Trampolines
static void bmsTaskEntry(void* param) {
  SmartUpsApp* app = static_cast<SmartUpsApp*>(param);
  app->bmsTaskLoop();
}

static void commTaskEntry(void* param) {
  SmartUpsApp* app = static_cast<SmartUpsApp*>(param);
  app->commTaskLoop();
}

SmartUpsApp::SmartUpsApp()
  : _leds(LED_BLUE_PIN, LED_RED_PIN),
    _bmsEventQueue(nullptr),
    _bmsTaskHandle(nullptr),
    _commTaskHandle(nullptr),
    _lastTelemetryPublish(0),
    _pendingWifiConnect(false) {
}

void SmartUpsApp::setup() {
  Serial.begin(SERIAL_BAUD_RATE);
  delay(300);

  Serial.println();
  Serial.println(F("======================================================"));
  Serial.println(F("   SmartUPS ESP32 Dual-Core Firmware with TI BQ769x0  "));
  Serial.println(F("======================================================"));
  Serial.printf(" [SYSTEM] Chip Model: %s, Cores: %d, CPU Freq: %d MHz\n",
                ESP.getChipModel(), ESP.getChipCores(), getCpuFrequencyMhz());
  Serial.printf(" [SYSTEM] Free Heap: %d bytes, SDK Version: %s\n",
                ESP.getFreeHeap(), ESP.getSdkVersion());

  // 1. Initialize LEDs & status
  _leds.init();
  _leds.setWaitingBleProvisioning();

  // 2. Initialize Non-Volatile Storage (NVS)
  _storage.begin();
  _config = _storage.getConfig();

  // 3. Create FreeRTOS Inter-Core Event Queue
  _bmsEventQueue = xQueueCreate(16, sizeof(BmsEvent));
  if (!_bmsEventQueue) {
    Serial.println(F("[ERROR] Failed to create FreeRTOS Inter-Core Event Queue!"));
  }

  // 4. Initialize WiFi & MAC Address
  _wifi.init();
  const String mac = _wifi.getMacAddress();
  Serial.printf("[APP] Device Hardware MAC: %s\n", mac.c_str());

  // 5. Setup BLE First-Connect Callbacks
  setupBleCallbacks();
  const String devName = _config.deviceName.isEmpty() ? String(DEFAULT_DEVICE_NAME) : _config.deviceName;
  _ble.init(devName, mac);
  _ble.startAdvertising();

  // 6. Setup MQTT Callbacks
  setupMqttCallbacks();

  // 7. Setup WiFi callbacks
  _wifi.setStatusCallback([this, mac](bool isConnected, const String& ip) {
    if (isConnected) {
      Serial.printf("[APP] WiFi connected, IP: %s\n", ip.c_str());
      _ble.updateStatus("{\"status\":\"connected\",\"ip\":\"" + ip + "\"}");
      _leds.setNormalAcGrid();

      _mqtt.init(mac, _config.mqttBroker, _config.mqttPort);
      _mqtt.connect();
    } else {
      Serial.println(F("[APP] WiFi disconnected"));
      _ble.updateStatus("{\"status\":\"wifi_disconnected\"}");
      _leds.setErrorState();
      _mqtt.disconnect();
    }
  });

  _wifi.setScanCallback([this](const String& scanJson) {
    Serial.println(F("[APP] Wi-Fi scan completed asynchronously, updating BLE..."));
    _ble.notifyWifiScanResult(scanJson);
  });

  // 8. Auto-connect WiFi if credentials saved
  if (_config.isConfigured && !_config.wifiSsid.isEmpty()) {
    Serial.printf("[APP] Saved WiFi credentials found for '%s'. Connecting...\n", _config.wifiSsid.c_str());
    _wifi.connect(_config.wifiSsid, _config.wifiPassword);
  } else {
    Serial.println(F("[APP] No WiFi configured. Waiting for BLE First-Connect provisioning..."));
  }

  // 9. Launch FreeRTOS Tasks on Dedicated CPU Cores
  // CORE 1: Real-Time Safety & BMS Hardware Loop (Priority 3 - High)
  xTaskCreatePinnedToCore(
    bmsTaskEntry,
    "BmsTask_Core1",
    STACK_BMS_TASK,
    this,
    PRIORITY_BMS_TASK,
    &_bmsTaskHandle,
    CORE_BMS
  );

  // CORE 0: Network, WiFi, BLE, MQTT, Flash Storage Loop (Priority 1 - Standard)
  xTaskCreatePinnedToCore(
    commTaskEntry,
    "CommTask_Core0",
    STACK_COMM_TASK,
    this,
    PRIORITY_COMM_TASK,
    &_commTaskHandle,
    CORE_COMM
  );

  Serial.println(F("[APP] Dual-core FreeRTOS tasks started successfully:"));
  Serial.println(F("  -> Core 1: BmsTask_Core1 (TI BQ769x0 AFE, Safety & Balancing)"));
  Serial.println(F("  -> Core 0: CommTask_Core0 (WiFi, BLE, MQTT, Cloud Sync)\n"));
}

void SmartUpsApp::bmsTaskLoop() {
  Serial.printf("[CORE 1] BmsTask started on Core %d\n", xPortGetCoreID());

  // Initialize BMS Manager & BQ769x0 on Core 1
  _bms.init(_bmsEventQueue);

  while (true) {
    // Execute real-time BMS cycle (250 ms decimation window matching BQ769x0 ADC/CC)
    _bms.updateRealTimeLoop();

    vTaskDelay(pdMS_TO_TICKS(BMS_SAMPLE_INTERVAL_MS));
  }
}

void SmartUpsApp::commTaskLoop() {
  Serial.printf("[CORE 0] CommTask started on Core %d\n", xPortGetCoreID());

  while (true) {
    // 1. Process Inter-Core Events from Core 1
    BmsEvent ev;
    while (_bmsEventQueue && xQueueReceive(_bmsEventQueue, &ev, 0) == pdTRUE) {
      handleBmsEvent(ev);
    }

    // 2. Network Stacks (WiFi & MQTT)
    _wifi.handleLoop();
    if (_wifi.isConnected()) {
      _mqtt.handleLoop();
    }

    // 3. LED Indicators State Machine
    _leds.update();

    // 4. Background WiFi Connection after BLE First-Connect
    if (_pendingWifiConnect) {
      _pendingWifiConnect = false;
      _leds.setConnectingWifi();
      Serial.printf("[CORE 0] Connecting to WiFi '%s'...\n", _pendingSsid.c_str());
      bool success = _wifi.connect(_pendingSsid, _pendingPass, 15000);
      if (success) {
        _leds.setNormalAcGrid();
        _ble.updateStatus("{\"status\":\"connected\",\"ip\":\"" + _wifi.getIpAddress() + "\"}");
        _mqtt.init(_wifi.getMacAddress(), _config.mqttBroker, _config.mqttPort);
        _mqtt.connect();
      } else {
        _leds.setErrorState();
        _ble.updateStatus("{\"status\":\"error\",\"message\":\"WiFi connection failed\"}");
      }
    }

    // 5. Periodic MQTT Telemetry Broadcast
    unsigned long now = millis();
    if (now - _lastTelemetryPublish >= TELEMETRY_INTERVAL_MS) {
      _lastTelemetryPublish = now;
      if (_mqtt.isConnected()) {
        publishTelemetryNow();
      }
    }

    vTaskDelay(pdMS_TO_TICKS(20)); // 20 ms yield
  }
}

void SmartUpsApp::loop() {
  // Main Arduino loop can remain lightweight or service serial CLI
  vTaskDelay(pdMS_TO_TICKS(100));
}

void SmartUpsApp::handleBmsEvent(const BmsEvent& ev) {
  Serial.printf("[CORE 0] Handling BMS Event: %s (Rem: %d min)\n", ev.description, ev.remainingMinutes);

  switch (ev.type) {
    case BmsEventType::POWER_MODE_CHANGED:
      if (ev.isAcOnline) {
        _leds.setNormalAcGrid();
        if (_mqtt.isConnected()) {
          _mqtt.publishEvent("power_switched_to_ac", ev.description, ev.remainingMinutes);
        }
      } else {
        _leds.setBatteryMode(ev.remainingMinutes <= 10);
        if (_mqtt.isConnected()) {
          _mqtt.publishEvent("power_switched_to_battery", ev.description, ev.remainingMinutes);
        }
      }
      publishTelemetryNow();
      break;

    case BmsEventType::THRESHOLD_ALERT_30M:
      if (_mqtt.isConnected()) _mqtt.publishEvent("battery_threshold_30", ev.description, 30);
      break;

    case BmsEventType::THRESHOLD_ALERT_15M:
      if (_mqtt.isConnected()) _mqtt.publishEvent("battery_threshold_15", ev.description, 15);
      break;

    case BmsEventType::THRESHOLD_ALERT_10M:
      _leds.setBatteryMode(true); // Fast blink
      if (_mqtt.isConnected()) _mqtt.publishEvent("battery_threshold_10", ev.description, 10);
      break;

    case BmsEventType::THRESHOLD_ALERT_5M:
      _leds.setBatteryMode(true);
      if (_mqtt.isConnected()) _mqtt.publishEvent("battery_threshold_5", ev.description, 5);
      break;

    case BmsEventType::FAULT_TRIGGERED:
      _leds.setErrorState();
      if (_mqtt.isConnected()) _mqtt.publishEvent("bms_hardware_fault", ev.description, ev.remainingMinutes);
      break;

    default:
      break;
  }
}

void SmartUpsApp::publishTelemetryNow() {
  BmsTelemetrySnapshot snap = _bms.getSnapshot();
  _mqtt.publishTelemetry(
    snap.upsTemp,
    snap.batteryTemp,
    snap.isAcOnline,
    snap.batteryLevel,
    snap.packVoltage,
    snap.powerWatts,
    snap.runtimeMinutes,
    snap.cellVoltages,
    snap.cellCount,
    snap.currentAmps,
    snap.balancingMask
  );
}

void SmartUpsApp::setupBleCallbacks() {
  _ble.setInfoRequestCallback([this]() -> String {
    DynamicJsonDocument infoDoc(384);
    infoDoc["name"] = _config.deviceName.isEmpty() ? String(DEFAULT_DEVICE_NAME) : _config.deviceName;
    infoDoc["mac"] = _wifi.getMacAddress();
    infoDoc["version"] = FIRMWARE_VERSION;
    infoDoc["wifiConnected"] = _wifi.isConnected();
    infoDoc["ip"] = _wifi.getIpAddress();
    infoDoc["ssid"] = _config.wifiSsid;
    infoDoc["chip"] = "TI_BQ769x0";
    infoDoc["hardwarePresent"] = _bms.getSnapshot().isHardwarePresent;
    String infoStr;
    serializeJson(infoDoc, infoStr);
    return infoStr;
  });

  _ble.setConnectionStateCallback([this](bool connected) {
    if (connected) {
      Serial.println(F("[APP] BLE client connected! Pre-scanning Wi-Fi networks in background..."));
      _wifi.triggerAsyncScan();
    }
  });

  _ble.setScanRequestCallback([this]() -> String {
    return _wifi.scanNetworksJson();
  });

  _ble.setCredentialsCallback([this](const String& ssid, const String& pass, const String& customName) {
    Serial.println(F("[APP] Received new WiFi credentials via BLE!"));
    _ble.updateStatus("{\"status\":\"connecting_wifi\"}");

    _storage.saveWifiCredentials(ssid, pass, customName);
    _config = _storage.getConfig();

    _pendingSsid = ssid;
    _pendingPass = pass;
    _pendingName = customName;
    _pendingWifiConnect = true;
  });
}

void SmartUpsApp::setupMqttCallbacks() {
  _mqtt.setCommandCallback([this](const String& command, const JsonDocument& doc) {
    Serial.printf("[APP] Received MQTT Command: %s\n", command.c_str());

    if (command == "ping") {
      _mqtt.publishEvent("pong", "ESP32 Dual-Core is alive", _bms.getSnapshot().runtimeMinutes);
    } else if (command == "toggle_power") {
      _bms.togglePowerMode();
    } else if (command == "publish_now") {
      publishTelemetryNow();
    } else if (command == "clear_faults") {
      _bms.clearHardwareFaults();
    } else if (command == "reboot") {
      Serial.println(F("[APP] Remote reboot requested via MQTT!"));
      delay(500);
      ESP.restart();
    }
  });
}
