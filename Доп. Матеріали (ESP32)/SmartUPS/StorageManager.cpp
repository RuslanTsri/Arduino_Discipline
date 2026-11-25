#include "StorageManager.h"

const char* StorageManager::PREFS_NAMESPACE = "smartups";

StorageManager::StorageManager() {}

bool StorageManager::begin() {
  return _prefs.begin(PREFS_NAMESPACE, false);
}

DeviceConfig StorageManager::getConfig() {
  DeviceConfig config;
  config.isConfigured = _prefs.getBool("configured", false);
  config.deviceName = _prefs.getString("dev_name", DEFAULT_DEVICE_NAME);
  config.wifiSsid = _prefs.getString("wifi_ssid", "");
  config.wifiPassword = _prefs.getString("wifi_pass", "");
  config.mqttBroker = _prefs.getString("mqtt_host", DEFAULT_MQTT_BROKER);
  config.mqttPort = _prefs.getInt("mqtt_port", DEFAULT_MQTT_PORT);
  return config;
}

bool StorageManager::saveWifiCredentials(const String& ssid, const String& password, const String& customName) {
  _prefs.putString("wifi_ssid", ssid);
  _prefs.putString("wifi_pass", password);
  _prefs.putBool("configured", true);

  if (customName.length() > 0) {
    _prefs.putString("dev_name", customName);
  }

  Serial.println(F("[Storage] WiFi credentials saved to NVS."));
  return true;
}

bool StorageManager::saveMqttConfig(const String& broker, int port) {
  _prefs.putString("mqtt_host", broker);
  _prefs.putInt("mqtt_port", port);
  Serial.println(F("[Storage] MQTT config saved to NVS."));
  return true;
}

bool StorageManager::setDeviceName(const String& name) {
  _prefs.putString("dev_name", name);
  return true;
}

void StorageManager::clearAll() {
  _prefs.clear();
  Serial.println(F("[Storage] Factory reset: all NVS preferences cleared."));
}
