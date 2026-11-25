#ifndef SMART_UPS_APP_H
#define SMART_UPS_APP_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include "Config.h"
#include "StorageManager.h"
#include "WifiManager.h"
#include "BleManager.h"
#include "MqttManager.h"
#include "BmsManager.h"
#include "LedIndicator.h"

class SmartUpsApp {
public:
  SmartUpsApp();
  void setup();
  void loop();

  // Force immediate telemetry publish
  void publishTelemetryNow();

  // Accessors for controllers (SerialCommander, etc.)
  BmsManager& getBms() { return _bms; }
  WifiManager& getWifi() { return _wifi; }
  MqttManager& getMqtt() { return _mqtt; }
  BleManager& getBle() { return _ble; }
  StorageManager& getStorage() { return _storage; }
  LedIndicator& getLeds() { return _leds; }

  // Task loops executed on specific ESP32 CPU cores
  void bmsTaskLoop();   // Pinned to Core 1 (Real-Time Safety & BMS)
  void commTaskLoop();  // Pinned to Core 0 (Network, WiFi, BLE, MQTT)

private:
  StorageManager _storage;
  WifiManager _wifi;
  BleManager _ble;
  MqttManager _mqtt;
  BmsManager _bms;
  LedIndicator _leds;

  DeviceConfig _config;

  QueueHandle_t _bmsEventQueue;
  TaskHandle_t _bmsTaskHandle;
  TaskHandle_t _commTaskHandle;

  unsigned long _lastTelemetryPublish;
  bool _pendingWifiConnect;
  String _pendingSsid;
  String _pendingPass;
  String _pendingName;

  void setupBleCallbacks();
  void setupMqttCallbacks();
  void handleBmsEvent(const BmsEvent& ev);
};

#endif // SMART_UPS_APP_H
