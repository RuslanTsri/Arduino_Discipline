#ifndef BLE_MANAGER_H
#define BLE_MANAGER_H

#include <Arduino.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLE2902.h>
#include "Config.h"

typedef std::function<void(const String& ssid, const String& pass, const String& customName)> BleCredentialsCallback;
typedef std::function<String()> BleWifiScanRequestCallback;
typedef std::function<String()> BleInfoRequestCallback;
typedef std::function<void(bool isConnected)> BleConnectionStateCallback;

class BleManager : public BLEServerCallbacks {
public:
  BleManager();
  void init(const String& deviceName, const String& macAddress);
  void startAdvertising();
  void stopAdvertising();

  void updateStatus(const String& statusJson);
  void notifyWifiScanResult(const String& scanJson);

  void setCredentialsCallback(BleCredentialsCallback callback);
  void setScanRequestCallback(BleWifiScanRequestCallback callback);
  void setInfoRequestCallback(BleInfoRequestCallback callback);
  void setConnectionStateCallback(BleConnectionStateCallback callback);

  bool isClientConnected() const;

  // BLEServerCallbacks overrides
  void onConnect(BLEServer* pServer) override;
  void onDisconnect(BLEServer* pServer) override;

private:
  BLEServer* _pServer;
  BLEService* _pService;
  BLECharacteristic* _pCharInfo;
  BLECharacteristic* _pCharScan;
  BLECharacteristic* _pCharCred;
  BLECharacteristic* _pCharStatus;

  String _deviceName;
  String _macAddress;
  bool _clientConnected;

  BleCredentialsCallback _credentialsCallback;
  BleWifiScanRequestCallback _scanRequestCallback;
  BleInfoRequestCallback _infoRequestCallback;
  BleConnectionStateCallback _connectionStateCallback;

  friend class BleCredCallbacks;
  friend class BleScanCallbacks;
  friend class BleInfoCallbacks;
};

#endif // BLE_MANAGER_H
