#include "MqttManager.h"

MqttManager::MqttManager()
    : _mqttClient(_wifiClient),
      _port(DEFAULT_MQTT_PORT),
      _lastReconnectAttempt(0) {}

void MqttManager::init(const String& macAddress, const String& broker, int port) {
  _macAddress = macAddress;
  _broker = broker;
  _port = port;

  String cleanMac = macAddress;
  cleanMac.replace(":", "");
  _clientId = "ESP32_SmartUPS_" + cleanMac;

  buildTopics();

  _mqttClient.setServer(_broker.c_str(), _port);
  _mqttClient.setBufferSize(1024); // Support medium sized JSON payloads
  _mqttClient.setCallback([this](char* topic, byte* payload, unsigned int length) {
    this->onMqttMessage(topic, payload, length);
  });

  Serial.printf("[MQTT] Initialized client '%s' for broker '%s:%d'\n",
                _clientId.c_str(), _broker.c_str(), _port);
}

void MqttManager::buildTopics() {
  String root = DEFAULT_MQTT_TOPIC_ROOT;
  _topicTelemetry = root + "/" + _macAddress + "/telemetry";
  _topicEvents = root + "/" + _macAddress + "/events";
  _topicStatus = root + "/" + _macAddress + "/status";
  _topicCommands = root + "/" + _macAddress + "/commands";

  Serial.println(F("[MQTT] Configured topics:"));
  Serial.println("  -> Telemetry: " + _topicTelemetry);
  Serial.println("  -> Events:    " + _topicEvents);
  Serial.println("  -> Status:    " + _topicStatus);
  Serial.println("  -> Commands:  " + _topicCommands);
}

bool MqttManager::connect() {
  if (_mqttClient.connected()) return true;

  Serial.printf("[MQTT] Connecting to %s:%d ...\n", _broker.c_str(), _port);

  // Last Will & Testament payload
  String willPayload = "{\"status\":\"offline\",\"mac\":\"" + _macAddress + "\"}";

  bool connected = _mqttClient.connect(
      _clientId.c_str(),
      nullptr,                      // username (optional)
      nullptr,                      // password (optional)
      _topicStatus.c_str(),         // willTopic
      1,                            // willQos
      true,                         // willRetain
      willPayload.c_str()           // willMessage
  );

  if (connected) {
    Serial.println(F("[MQTT] Connected successfully!"));
    publishStatus(true);
    _mqttClient.subscribe(_topicCommands.c_str());
    Serial.printf("[MQTT] Subscribed to commands: %s\n", _topicCommands.c_str());
    return true;
  } else {
    Serial.printf("[MQTT] Connect failed, state rc=%d\n", _mqttClient.state());
    return false;
  }
}

void MqttManager::disconnect() {
  if (_mqttClient.connected()) {
    publishStatus(false);
    _mqttClient.disconnect();
  }
}

void MqttManager::handleLoop() {
  if (!_mqttClient.connected()) {
    unsigned long now = millis();
    if (now - _lastReconnectAttempt > MQTT_RETRY_INTERVAL_MS) {
      _lastReconnectAttempt = now;
      if (connect()) {
        _lastReconnectAttempt = 0;
      }
    }
  } else {
    _mqttClient.loop();
  }
}

bool MqttManager::publishTelemetry(
    float upsTemp,
    float batteryTemp,
    bool isAcOnline,
    float batteryLevel,
    float voltage,
    float loadWatts,
    int runtimeMinutes,
    const float* cellVoltages,
    uint8_t cellCount,
    float currentAmps,
    uint16_t balancingMask) {

  if (!_mqttClient.connected()) return false;

  DynamicJsonDocument doc(1024);
  doc["type"] = "telemetry";
  doc["mac"] = _macAddress;
  doc["upsTemp"] = serialized(String(upsTemp, 1));
  doc["batteryTemp"] = serialized(String(batteryTemp, 1));
  doc["isAcOnline"] = isAcOnline;
  doc["batteryLevel"] = serialized(String(batteryLevel, 1));
  doc["voltage"] = serialized(String(voltage, 2));
  doc["loadWatts"] = serialized(String(loadWatts, 1));
  doc["runtimeMinutes"] = runtimeMinutes;
  doc["currentAmps"] = serialized(String(currentAmps, 2));
  doc["balancingMask"] = balancingMask;
  doc["timestamp"] = millis();

  if (cellVoltages != nullptr && cellCount > 0) {
    JsonArray cellsArr = doc.createNestedArray("cells");
    for (uint8_t i = 0; i < cellCount; i++) {
      cellsArr.add(serialized(String(cellVoltages[i], 3)));
    }
  }

  String payload;
  serializeJson(doc, payload);

  bool ok = _mqttClient.publish(_topicTelemetry.c_str(), payload.c_str());
  if (ok) {
    Serial.printf("[MQTT] Sent telemetry -> AC:%s | Bat:%.0f%% | %.2fV | Rem:%d min | I:%.2fA\n",
                  isAcOnline ? "ON" : "OFF(BAT)", batteryLevel, voltage, runtimeMinutes, currentAmps);
  } else {
    Serial.println(F("[MQTT] Failed to publish telemetry"));
  }
  return ok;
}

bool MqttManager::publishEvent(const String& eventCode, const String& message, int remainingMinutes) {
  if (!_mqttClient.connected()) return false;

  DynamicJsonDocument doc(512);
  doc["type"] = "event";
  doc["mac"] = _macAddress;
  doc["event"] = eventCode;
  doc["message"] = message;
  doc["remainingMinutes"] = remainingMinutes;
  doc["timestamp"] = millis();

  String payload;
  serializeJson(doc, payload);

  bool ok = _mqttClient.publish(_topicEvents.c_str(), payload.c_str());
  Serial.printf("[MQTT] >>> EVENT SENT: [%s] '%s' (rem: %d min) - %s\n",
                eventCode.c_str(), message.c_str(), remainingMinutes, ok ? "OK" : "FAIL");
  return ok;
}

bool MqttManager::publishStatus(bool isOnline, const String& ip) {
  if (!_mqttClient.connected()) return false;

  DynamicJsonDocument doc(256);
  doc["type"] = "status";
  doc["mac"] = _macAddress;
  doc["status"] = isOnline ? "online" : "offline";
  if (ip.length() > 0) {
    doc["ip"] = ip;
  }
  doc["version"] = FIRMWARE_VERSION;

  String payload;
  serializeJson(doc, payload);

  return _mqttClient.publish(_topicStatus.c_str(), payload.c_str(), true); // retain = true
}

bool MqttManager::isConnected() {
  return _mqttClient.connected();
}

void MqttManager::setCommandCallback(MqttCommandCallback callback) {
  _commandCallback = callback;
}

void MqttManager::onMqttMessage(char* topic, byte* payload, unsigned int length) {
  String message;
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  Serial.printf("[MQTT] Received on %s: %s\n", topic, message.c_str());

  DynamicJsonDocument doc(512);
  DeserializationError err = deserializeJson(doc, message);
  if (!err && _commandCallback) {
    String cmd = doc["command"] | "";
    _commandCallback(cmd, doc);
  }
}
