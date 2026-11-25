#ifndef STORAGE_MANAGER_H
#define STORAGE_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>
#include "Config.h"

struct DeviceConfig {
  bool isConfigured;
  String deviceName;
  String wifiSsid;
  String wifiPassword;
  String mqttBroker;
  int mqttPort;
};

class StorageManager {
public:
  StorageManager();
  bool begin();

  DeviceConfig getConfig();
  bool saveWifiCredentials(const String& ssid, const String& password, const String& customName = "");
  bool saveMqttConfig(const String& broker, int port);
  bool setDeviceName(const String& name);
  void clearAll(); // Factory reset

private:
  Preferences _prefs;
  static const char* PREFS_NAMESPACE;
};

#endif // STORAGE_MANAGER_H
