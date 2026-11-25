#ifndef WIFI_MANAGER_H
#define WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <ArduinoJson.h>
#include <vector>
#include <algorithm>

typedef std::function<void(bool isConnected, const String& ip)> WifiStatusCallback;
typedef std::function<void(const String& scanJson)> WifiScanCallback;

class WifiManager {
public:
  WifiManager();
  void init(const String& macOverride = "");
  
  bool connect(const String& ssid, const String& password, uint32_t timeoutMs = 15000);
  void disconnect();
  void handleLoop();

  void triggerAsyncScan();
  String scanNetworksJson();
  bool isConnected() const;

  String getMacAddress() const;
  String getIpAddress() const;
  int32_t getRssi() const;

  void setStatusCallback(WifiStatusCallback callback);
  void setScanCallback(WifiScanCallback callback);

private:
  String _macAddress;
  bool _lastConnectedState;
  uint8_t _disconnectCount;
  unsigned long _lastReconnectAttempt;
  String _lastSsid;
  String _lastPassword;
  WifiStatusCallback _statusCallback;
  WifiScanCallback _scanCallback;

  String _cachedScanJson;
  unsigned long _lastScanTime;
  bool _isAsyncScanRunning;

  void formatMacAddress();
  String formatScanResults(int16_t n);
};

#endif // WIFI_MANAGER_H
