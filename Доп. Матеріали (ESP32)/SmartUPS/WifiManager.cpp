#include "WifiManager.h"
#include "Config.h"

struct ScannedNetworkEntry {
  String ssid;
  int32_t rssi;
  bool secured;
};

WifiManager::WifiManager()
    : _lastConnectedState(false),
      _disconnectCount(0),
      _lastReconnectAttempt(0),
      _lastScanTime(0),
      _isAsyncScanRunning(false) {}

void WifiManager::init(const String& macOverride) {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.persistent(false);
  WiFi.disconnect(true);
  delay(100);

  if (macOverride.length() > 0) {
    _macAddress = macOverride;
  } else {
    formatMacAddress();
  }

  Serial.print(F("[WiFi] Initialized. ESP32 MAC: "));
  Serial.println(_macAddress);
}

void WifiManager::formatMacAddress() {
  uint8_t mac[6];
  WiFi.macAddress(mac);
  char buf[18];
  snprintf(buf, sizeof(buf), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  _macAddress = String(buf);
}

bool WifiManager::connect(const String& ssid, const String& password, uint32_t timeoutMs) {
  _lastSsid = ssid;
  _lastPassword = password;
  _lastReconnectAttempt = millis(); // Запобігаємо конфлікту з handleLoop()

  Serial.printf("[WiFi] Connecting to SSID: '%s' ...\n", ssid.c_str());

  // Повне скидання стеку перед підключенням (запобігає помилці 'wifi:sta is connecting')
  WiFi.disconnect(true, false);
  delay(80);
  WiFi.mode(WIFI_OFF);
  delay(80);
  WiFi.mode(WIFI_STA);
  delay(80);

  if (password.length() > 0) {
    WiFi.begin(ssid.c_str(), password.c_str());
  } else {
    WiFi.begin(ssid.c_str()); // Для відкритих мереж (без пароля)
  }

  unsigned long start = millis();
  while (WiFi.status() != WL_CONNECTED && (millis() - start < timeoutMs)) {
    delay(250);
    Serial.print('.');
  }
  Serial.println();

  if (WiFi.status() == WL_CONNECTED) {
    _lastConnectedState = true;
    _disconnectCount = 0;
    Serial.printf("[WiFi] Connected! IP: %s | RSSI: %d dBm\n",
                  getIpAddress().c_str(), getRssi());
    if (_statusCallback) {
      _statusCallback(true, getIpAddress());
    }
    return true;
  } else {
    _lastConnectedState = false;
    Serial.printf("[WiFi] Connection failed (Status: %d)\n", WiFi.status());
    if (_statusCallback) {
      _statusCallback(false, "");
    }
    return false;
  }
}

void WifiManager::disconnect() {
  WiFi.disconnect(true);
  _lastConnectedState = false;
}

void WifiManager::triggerAsyncScan() {
  if (_isAsyncScanRunning) return;
  Serial.println(F("[WiFi] Launching async 2.4 GHz background scan..."));
  WiFi.mode(WIFI_STA);
  int16_t res = WiFi.scanNetworks(true, false, false, 80); // async = true, 80ms/канал
  if (res == WIFI_SCAN_RUNNING) {
    _isAsyncScanRunning = true;
  }
}

String WifiManager::formatScanResults(int16_t n) {
  if (n <= 0) {
    Serial.println(F("[WiFi] No networks found."));
    return "[]";
  }

  Serial.printf("[WiFi] Found %d raw networks. Deduplicating and sorting...\n", n);

  std::vector<ScannedNetworkEntry> list;
  for (int i = 0; i < n; ++i) {
    String s = WiFi.SSID(i);
    s.trim();
    if (s.length() == 0) continue; // Ігноруємо приховані мережі

    bool found = false;
    for (auto& item : list) {
      if (item.ssid == s) {
        found = true;
        if (WiFi.RSSI(i) > item.rssi) {
          item.rssi = WiFi.RSSI(i);
        }
        break;
      }
    }
    if (!found) {
      ScannedNetworkEntry net;
      net.ssid = s;
      net.rssi = WiFi.RSSI(i);
      net.secured = (WiFi.encryptionType(i) != WIFI_AUTH_OPEN);
      list.push_back(net);
    }
  }

  // Сортуємо: найсильніший сигнал зверху
  std::sort(list.begin(), list.end(), [](const ScannedNetworkEntry& a, const ScannedNetworkEntry& b) {
    return a.rssi > b.rssi;
  });

  // Обмежуємо топ-10 для ідеального вміщення в BLE MTU без фрагментації
  DynamicJsonDocument doc(2048);
  JsonArray array = doc.to<JsonArray>();

  size_t count = 0;
  for (const auto& net : list) {
    if (count++ >= 10) break;
    JsonObject obj = array.createNestedObject();
    obj["ssid"] = net.ssid;
    obj["rssi"] = net.rssi;
    obj["secured"] = net.secured;
  }

  String output;
  serializeJson(doc, output);
  Serial.printf("[WiFi] Scan payload prepared (%d bytes, %d networks)\n", output.length(), count);
  return output;
}

String WifiManager::scanNetworksJson() {
  // 1. Якщо є свіжий кеш (< 45 секунд), віддаємо миттєво (0 мс затримки, радіо не блокується)
  if (millis() - _lastScanTime < 45000 && _cachedScanJson.length() > 5) {
    Serial.println(F("[WiFi] Returning cached scan results instantly."));
    return _cachedScanJson;
  }

  // 2. Якщо вже триває асинхронне сканування, чекаємо трохи
  if (_isAsyncScanRunning) {
    unsigned long waitStart = millis();
    while (WiFi.scanComplete() == WIFI_SCAN_RUNNING && (millis() - waitStart < 1200)) {
      delay(50);
    }
    int16_t res = WiFi.scanComplete();
    if (res >= 0) {
      _isAsyncScanRunning = false;
      _cachedScanJson = formatScanResults(res);
      _lastScanTime = millis();
      WiFi.scanDelete();
      return _cachedScanJson;
    }
  }

  // 3. Швидке активне сканування (80 мс на канал замість 300 мс)
  Serial.println(F("[WiFi] Scanning 2.4 GHz channels (fast active mode)..."));
  WiFi.mode(WIFI_STA);
  int16_t n = WiFi.scanNetworks(false, false, false, 80);
  _cachedScanJson = formatScanResults(n);
  _lastScanTime = millis();
  WiFi.scanDelete();
  return _cachedScanJson;
}

void WifiManager::handleLoop() {
  // 1. Перевірка завершення фонового асинхронного сканування
  if (_isAsyncScanRunning) {
    int16_t scanRes = WiFi.scanComplete();
    if (scanRes >= 0) {
      _isAsyncScanRunning = false;
      _cachedScanJson = formatScanResults(scanRes);
      _lastScanTime = millis();
      WiFi.scanDelete();
      if (_scanCallback) {
        _scanCallback(_cachedScanJson);
      }
    } else if (scanRes == WIFI_SCAN_FAILED) {
      _isAsyncScanRunning = false;
      Serial.println(F("[WiFi] Async scan finished with error."));
    }
  }

  // 2. Перевірка стану з'єднання
  bool connected = isConnected();

  if (connected) {
    _disconnectCount = 0;
    if (!_lastConnectedState) {
      _lastConnectedState = true;
      if (_statusCallback) {
        _statusCallback(true, getIpAddress());
      }
    }
  } else {
    // Дебаунс: фіксуємо відключення лише після 5 поспіль невдалих перевірок
    _disconnectCount++;
    if (_disconnectCount >= 5 && _lastConnectedState) {
      _lastConnectedState = false;
      if (_statusCallback) {
        _statusCallback(false, "");
      }
    }
  }

  // 3. Фонове відновлення якщо зв'язок втрачено
  if (!connected && _lastSsid.length() > 0 && !_lastConnectedState && !_isAsyncScanRunning) {
    if (millis() - _lastReconnectAttempt > WIFI_RETRY_INTERVAL_MS) {
      _lastReconnectAttempt = millis();
      wl_status_t currentStatus = WiFi.status();
      if (currentStatus != WL_CONNECTED && currentStatus != WL_IDLE_STATUS) {
        Serial.println(F("[WiFi] Reconnecting..."));
        WiFi.begin(_lastSsid.c_str(), _lastPassword.c_str());
      }
    }
  }
}

bool WifiManager::isConnected() const {
  return WiFi.status() == WL_CONNECTED;
}

String WifiManager::getMacAddress() const {
  return _macAddress;
}

String WifiManager::getIpAddress() const {
  if (isConnected()) {
    return WiFi.localIP().toString();
  }
  return "0.0.0.0";
}

int32_t WifiManager::getRssi() const {
  return WiFi.RSSI();
}

void WifiManager::setStatusCallback(WifiStatusCallback callback) {
  _statusCallback = callback;
}

void WifiManager::setScanCallback(WifiScanCallback callback) {
  _scanCallback = callback;
}
