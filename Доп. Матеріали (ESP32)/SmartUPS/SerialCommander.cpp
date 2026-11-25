#include "SerialCommander.h"
#include "BmsManager.h"
#include "WifiManager.h"
#include "MqttManager.h"
#include "BleManager.h"
#include "StorageManager.h"

SerialCommander::SerialCommander()
  : _bms(nullptr),
    _wifi(nullptr),
    _mqtt(nullptr),
    _ble(nullptr),
    _storage(nullptr),
    _onPublishTelemetry(nullptr) {
}

void SerialCommander::init(
  BmsManager* bms,
  WifiManager* wifi,
  MqttManager* mqtt,
  BleManager* ble,
  StorageManager* storage,
  std::function<void()> onPublishTelemetry
) {
  _bms = bms;
  _wifi = wifi;
  _mqtt = mqtt;
  _ble = ble;
  _storage = storage;
  _onPublishTelemetry = onPublishTelemetry;
}

void SerialCommander::handleLoop() {
  if (!Serial.available()) return;

  char cmd = (char)Serial.read();

  // Ignore carriage returns, newlines, spaces
  if (cmd == '\r' || cmd == '\n' || cmd == ' ') return;

  executeCommand(cmd);
}

void SerialCommander::executeCommand(char cmd) {
  Serial.println();
  switch (cmd) {
    case 'c':
    case 'C':
      printCellVoltages();
      break;

    case 'i':
    case 'I':
      printInaTelemetry();
      break;

    case 'd':
    case 'D':
      if (_bms) {
        _bms->getAfe().printRegisterDump();
      }
      break;

    case 'b':
    case 'B':
      Serial.println(F(">> [COMMANDER] Switching to BATTERY mode (simulates 220V grid failure)..."));
      if (_bms) _bms->setAcOnlineOverride(false);
      break;

    case 'g':
    case 'G':
      Serial.println(F(">> [COMMANDER] Switching to AC GRID 220V mode (mains restored)..."));
      if (_bms) _bms->setAcOnlineOverride(true);
      break;

    case '3':
      Serial.println(F(">> [COMMANDER] Triggering 30 min remaining threshold alert..."));
      if (_bms) _bms->setSimulatedRuntime(30);
      break;

    case '1':
      Serial.println(F(">> [COMMANDER] Triggering 15 min remaining threshold alert..."));
      if (_bms) _bms->setSimulatedRuntime(15);
      break;

    case '0':
      Serial.println(F(">> [COMMANDER] Triggering 10 min remaining threshold alert..."));
      if (_bms) _bms->setSimulatedRuntime(10);
      break;

    case '5':
      Serial.println(F(">> [COMMANDER] Triggering 5 min critical remaining threshold alert..."));
      if (_bms) _bms->setSimulatedRuntime(5);
      break;

    case 'f':
    case 'F':
      Serial.println(F(">> [COMMANDER] Clearing BMS hardware faults on BQ769x0..."));
      if (_bms) _bms->clearHardwareFaults();
      break;

    case 'e':
    case 'E': {
      if (_bms) {
        bool newState = !_bms->getAfe().isDsgEnabled();
        Serial.printf(">> [COMMANDER] Toggling Power FETs to %s...\n", newState ? "ENABLED" : "DISABLED");
        _bms->toggleFet(true, newState);
        _bms->toggleFet(false, newState);
      }
      break;
    }

    case 't':
    case 'T':
      Serial.println(F(">> [COMMANDER] Forcing immediate telemetry publish..."));
      if (_onPublishTelemetry) {
        _onPublishTelemetry();
      }
      break;

    case 's':
    case 'S':
      printStatus();
      break;

    case 'w':
    case 'W':
      if (_wifi) {
        Serial.println(F(">> [COMMANDER] Scanning available 2.4GHz WiFi networks..."));
        String json = _wifi->scanNetworksJson();
        Serial.printf("WiFi Scan Result: %s\n", json.c_str());
      }
      break;

    case 'x':
    case 'X':
      if (_storage) {
        Serial.println(F(">> [COMMANDER] Erasing NVS credentials and rebooting..."));
        _storage->clearConfig();
        delay(500);
        ESP.restart();
      }
      break;

    case 'r':
    case 'R':
      Serial.println(F(">> [COMMANDER] Restarting ESP32..."));
      delay(500);
      ESP.restart();
      break;

    case '?':
    case 'h':
    case 'H':
    default:
      printHelp();
      break;
  }
}

void SerialCommander::printInaTelemetry() {
  if (!_bms) return;

  BmsTelemetrySnapshot snap = _bms->getSnapshot();

  Serial.println(F("\n========================================================"));
  Serial.printf ("       INA3221 TRIPLE-CHANNEL POWER MONITOR STATUS      \n");
  Serial.println(F("========================================================"));
  Serial.printf (" Hardware Mode: %s (I2C: 0x40)\n", snap.isInaPresent ? "PHYSICAL INA3221" : "SIMULATED SENSOR");
  Serial.println(F("--------------------------------------------------------"));
  Serial.println(F(" Channel | Role            | Bus (V) | Shunt (mV) | Current (A) | Power (W)"));
  Serial.println(F(" --------+-----------------+---------+------------+-------------+----------"));
  Serial.printf ("   CH 1  | Input / Grid    | %7.2f | %10.2f | %11.2f | %9.1f\n",
                snap.gridIna.busVoltage, snap.gridIna.shuntVoltage, snap.gridIna.currentAmps, snap.gridIna.powerWatts);
  Serial.printf ("   CH 2  | Battery Pack    | %7.2f | %10.2f | %11.2f | %9.1f\n",
                snap.batteryIna.busVoltage, snap.batteryIna.shuntVoltage, snap.batteryIna.currentAmps, snap.batteryIna.powerWatts);
  Serial.printf ("   CH 3  | Output Load     | %7.2f | %10.2f | %11.2f | %9.1f\n",
                snap.loadIna.busVoltage, snap.loadIna.shuntVoltage, snap.loadIna.currentAmps, snap.loadIna.powerWatts);
  Serial.println(F("--------------------------------------------------------"));
  Serial.printf (" Grid Presence: %s (Vbus1 > 10.0V)\n", snap.isAcOnline ? "ONLINE (220V AC Active)" : "OFFLINE (Blackout / Battery Mode)");
  Serial.printf (" True Output Load: %.1f Watts (CH 3 Direct Sense)\n", snap.loadIna.powerWatts);
  Serial.println(F("========================================================\n"));
}

void SerialCommander::printCellVoltages() {
  if (!_bms) return;

  BmsTelemetrySnapshot snap = _bms->getSnapshot();

  Serial.println(F("\n========================================================"));
  Serial.printf ("       BQ769x0 CELL VOLTAGES & REAL-TIME STATUS         \n");
  Serial.println(F("========================================================"));
  Serial.printf (" Hardware Mode: %s\n", snap.isHardwarePresent ? "PHYSICAL CHIP (I2C)" : "SIMULATED AFE");
  Serial.printf (" Pack Voltage:  %.3f V  (Cell Count: %d)\n", snap.packVoltage, snap.cellCount);
  Serial.printf (" Current:       %.2f A  (Power: %.1f W)\n", snap.currentAmps, snap.powerWatts);
  Serial.printf (" State of Chg:  %.1f %%\n", snap.batteryLevel);
  Serial.printf (" Runtime:       %d min (%s)\n", snap.runtimeMinutes, snap.isAcOnline ? "AC Grid" : "Battery Mode");
  Serial.printf (" Temperatures:  Die: %.1f °C | Pack: %.1f °C\n", snap.upsTemp, snap.batteryTemp);
  Serial.printf (" Balancing:     Mask: 0x%04X\n", snap.balancingMask);
  Serial.println(F("--------------------------------------------------------"));
  Serial.println(F(" Cell # | Voltage | Status"));
  Serial.println(F(" -------+---------+------------------"));

  for (uint8_t i = 0; i < snap.cellCount; i++) {
    bool isBal = (snap.balancingMask & (1 << i)) != 0;
    Serial.printf("   VC%-2d | %.3f V  | %s\n",
                  i + 1, snap.cellVoltages[i], isBal ? "[BALANCING ACTIVE]" : "Normal");
  }

  Serial.println(F("========================================================\n"));
}

void SerialCommander::printStatus() {
  Serial.println(F("\n========================================================"));
  Serial.println(F("          SmartUPS ESP32 Dual-Core System Info          "));
  Serial.println(F("========================================================"));
  Serial.printf (" Firmware Version:   %s\n", FIRMWARE_VERSION);
  Serial.printf (" Active CPU Cores:   %d (Core 0: Network | Core 1: BMS)\n", ESP.getChipCores());
  Serial.printf (" CPU Clock Speed:    %d MHz\n", getCpuFrequencyMhz());
  Serial.printf (" Free Heap Memory:   %d bytes (Min: %d)\n", ESP.getFreeHeap(), ESP.getMinFreeHeap());

  if (_wifi) {
    Serial.printf(" WiFi Status:        %s (SSID: %s, IP: %s)\n",
                  _wifi->isConnected() ? "CONNECTED" : "DISCONNECTED",
                  WiFi.SSID().c_str(),
                  _wifi->getIpAddress().c_str());
    Serial.printf(" MAC Address:        %s\n", _wifi->getMacAddress().c_str());
  }

  if (_mqtt) {
    Serial.printf(" MQTT Broker Status: %s\n",
                  _mqtt->isConnected() ? "CONNECTED" : "DISCONNECTED");
  }

  if (_ble) {
    Serial.printf(" BLE Provisioning:   %s\n",
                  _ble->isClientConnected() ? "CLIENT CONNECTED" : "ADVERTISING ACTIVE");
  }

  if (_bms) {
    BmsTelemetrySnapshot snap = _bms->getSnapshot();
    Serial.printf(" BMS AFE Chip:       %s (Hardware: %s)\n",
                  snap.isHardwarePresent ? "TI BQ769x0" : "Emulated AFE",
                  snap.isHardwarePresent ? "OK" : "Virtual Mode");
    Serial.printf(" Battery Mode:       %s (SoC: %.1f%%, %.2fV, Rem: %d min)\n",
                  snap.isAcOnline ? "AC 220V Grid" : "Battery Inverter",
                  snap.batteryLevel, snap.packVoltage, snap.runtimeMinutes);
  }
  Serial.println(F("========================================================\n"));
}

void SerialCommander::printHelp() {
  Serial.println(F("\n========================================================"));
  Serial.println(F("          SmartUPS Interactive CLI Test Menu            "));
  Serial.println(F("========================================================"));
  Serial.println(F(" [c] - Print individual cell voltages & balancing"));
  Serial.println(F(" [i] - Print INA3221 3-channel power monitor (Grid, Bat, Load)"));
  Serial.println(F(" [d] - Register dump of BQ769x0 AFE (0x00 - 0x33, 0x50+)"));
  Serial.println(F(" [b] - Simulate switching to BATTERY (outage of 220V)"));
  Serial.println(F(" [g] - Simulate switching to AC GRID 220V (mains back)"));
  Serial.println(F(" [3] - Trigger 30 min remaining threshold alert"));
  Serial.println(F(" [1] - Trigger 15 min remaining threshold alert"));
  Serial.println(F(" [0] - Trigger 10 min remaining threshold alert"));
  Serial.println(F(" [5] - Trigger 5 min critical remaining threshold alert"));
  Serial.println(F(" [f] - Clear BQ769x0 hardware faults (OV/UV/OCD/SCD)"));
  Serial.println(F(" [e] - Toggle Power FET drivers (CHG & DSG)"));
  Serial.println(F(" [t] - Force immediate MQTT telemetry publication"));
  Serial.println(F(" [w] - Scan 2.4 GHz WiFi networks"));
  Serial.println(F(" [s] - Print system diagnostic info & core affinity"));
  Serial.println(F(" [x] - Clear NVS configuration and reboot"));
  Serial.println(F(" [r] - Reboot ESP32 microcontroller"));
  Serial.println(F(" [?] - Show this interactive help menu"));
  Serial.println(F("========================================================\n"));
}
