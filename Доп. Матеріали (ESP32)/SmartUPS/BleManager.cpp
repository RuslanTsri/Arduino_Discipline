#include "BleManager.h"
#include <ArduinoJson.h>

class BleCredCallbacks : public BLECharacteristicCallbacks {
public:
  BleCredCallbacks(BleManager* manager) : _manager(manager) {}

  void onWrite(BLECharacteristic* pCharacteristic) override {
    String value = pCharacteristic->getValue().c_str();
    if (value.length() == 0) return;

    Serial.printf("[BLE] Received Credentials Payload (%d bytes): %s\n", value.length(), value.c_str());

    DynamicJsonDocument doc(512);
    DeserializationError error = deserializeJson(doc, value);

    if (error) {
      Serial.printf("[BLE] JSON Parse failed: %s\n", error.c_str());
      return;
    }

    String ssid = doc["ssid"] | "";
    String pass = doc["pass"] | "";
    String name = doc["name"] | "";

    if (ssid.length() > 0 && _manager->_credentialsCallback) {
      _manager->_credentialsCallback(ssid, pass, name);
    }
  }

private:
  BleManager* _manager;
};

class BleScanCallbacks : public BLECharacteristicCallbacks {
public:
  BleScanCallbacks(BleManager* manager) : _manager(manager) {}

  void onRead(BLECharacteristic* pCharacteristic) override {
    Serial.println(F("[BLE] Wi-Fi scan requested via BLE read."));
    if (_manager->_scanRequestCallback) {
      String scanResult = _manager->_scanRequestCallback();
      pCharacteristic->setValue(scanResult.c_str());
    }
  }

private:
  BleManager* _manager;
};

class BleInfoCallbacks : public BLECharacteristicCallbacks {
public:
  BleInfoCallbacks(BleManager* manager) : _manager(manager) {}

  void onRead(BLECharacteristic* pCharacteristic) override {
    if (_manager->_infoRequestCallback) {
      String infoStr = _manager->_infoRequestCallback();
      pCharacteristic->setValue(infoStr.c_str());
    }
  }

private:
  BleManager* _manager;
};

BleManager::BleManager()
    : _pServer(nullptr),
      _pService(nullptr),
      _pCharInfo(nullptr),
      _pCharScan(nullptr),
      _pCharCred(nullptr),
      _pCharStatus(nullptr),
      _clientConnected(false) {}

void BleManager::init(const String& deviceName, const String& macAddress) {
  _deviceName = deviceName;
  _macAddress = macAddress;

  // Format advertised BLE name: e.g. "SmartUPS-ESP32-4490"
  String shortMac = macAddress;
  shortMac.replace(":", "");
  if (shortMac.length() >= 4) {
    shortMac = shortMac.substring(shortMac.length() - 4);
  }
  String advertisedName = "SmartUPS-" + shortMac;

  BLEDevice::init(advertisedName.c_str());
  _pServer = BLEDevice::createServer();
  _pServer->setCallbacks(this);

  _pService = _pServer->createService(BLE_SERVICE_UUID);

  // 1. Device Info Characteristic (Read)
  _pCharInfo = _pService->createCharacteristic(
      BLE_CHAR_DEVICE_INFO_UUID,
      BLECharacteristic::PROPERTY_READ);
  _pCharInfo->setCallbacks(new BleInfoCallbacks(this));
  
  DynamicJsonDocument infoDoc(256);
  infoDoc["name"] = _deviceName;
  infoDoc["mac"] = _macAddress;
  infoDoc["version"] = FIRMWARE_VERSION;
  String infoStr;
  serializeJson(infoDoc, infoStr);
  _pCharInfo->setValue(infoStr.c_str());

  // 2. Wi-Fi Scan Characteristic (Read / Notify)
  _pCharScan = _pService->createCharacteristic(
      BLE_CHAR_WIFI_SCAN_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  _pCharScan->addDescriptor(new BLE2902());
  _pCharScan->setCallbacks(new BleScanCallbacks(this));

  // 3. Wi-Fi Credentials Characteristic (Write + Write Without Response)
  _pCharCred = _pService->createCharacteristic(
      BLE_CHAR_WIFI_CRED_UUID,
      BLECharacteristic::PROPERTY_WRITE | BLECharacteristic::PROPERTY_WRITE_NR);
  _pCharCred->setCallbacks(new BleCredCallbacks(this));

  // 4. Status & Connection Feedback Characteristic (Read / Notify)
  _pCharStatus = _pService->createCharacteristic(
      BLE_CHAR_STATUS_UUID,
      BLECharacteristic::PROPERTY_READ | BLECharacteristic::PROPERTY_NOTIFY);
  _pCharStatus->addDescriptor(new BLE2902());

  _pService->start();

  startAdvertising();
  Serial.printf("[BLE] Initialized advertising as '%s'. Service UUID: %s\n",
                advertisedName.c_str(), BLE_SERVICE_UUID);
}

void BleManager::startAdvertising() {
  BLEAdvertising* pAdvertising = BLEDevice::getAdvertising();
  pAdvertising->addServiceUUID(BLE_SERVICE_UUID);
  pAdvertising->setScanResponse(true);
  pAdvertising->setMinPreferred(0x06); // Functions that help with iPhone connections issue
  pAdvertising->setMinPreferred(0x12);
  BLEDevice::startAdvertising();
  Serial.println(F("[BLE] Advertising started. Ready for First-Connect."));
}

void BleManager::stopAdvertising() {
  BLEDevice::stopAdvertising();
  Serial.println(F("[BLE] Advertising stopped."));
}

void BleManager::updateStatus(const String& statusJson) {
  if (_pCharStatus) {
    _pCharStatus->setValue(statusJson.c_str());
    if (_clientConnected) {
      _pCharStatus->notify();
    }
  }
}

void BleManager::notifyWifiScanResult(const String& scanJson) {
  if (_pCharScan) {
    _pCharScan->setValue(scanJson.c_str());
    if (_clientConnected) {
      _pCharScan->notify();
    }
  }
}

void BleManager::setCredentialsCallback(BleCredentialsCallback callback) {
  _credentialsCallback = callback;
}

void BleManager::setScanRequestCallback(BleWifiScanRequestCallback callback) {
  _scanRequestCallback = callback;
}

void BleManager::setInfoRequestCallback(BleInfoRequestCallback callback) {
  _infoRequestCallback = callback;
}

void BleManager::setConnectionStateCallback(BleConnectionStateCallback callback) {
  _connectionStateCallback = callback;
}

bool BleManager::isClientConnected() const {
  return _clientConnected;
}

void BleManager::onConnect(BLEServer* pServer) {
  _clientConnected = true;
  Serial.println(F("[BLE] Mobile app connected via BLE!"));
  if (_connectionStateCallback) {
    _connectionStateCallback(true);
  }
}

void BleManager::onDisconnect(BLEServer* pServer) {
  _clientConnected = false;
  Serial.println(F("[BLE] Mobile app disconnected from BLE."));
  if (_connectionStateCallback) {
    _connectionStateCallback(false);
  }
  // Restart advertising to allow re-connection
  startAdvertising();
}
