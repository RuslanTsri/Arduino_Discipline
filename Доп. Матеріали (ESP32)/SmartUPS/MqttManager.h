#ifndef MQTT_MANAGER_H
#define MQTT_MANAGER_H

#include <Arduino.h>
#include <WiFiClient.h>
#include <PubSubClient.h>
#include <ArduinoJson.h>
#include "Config.h"

typedef std::function<void(const String& command, const JsonDocument& doc)> MqttCommandCallback;

class MqttManager {
public:
  MqttManager();
  void init(const String& macAddress, const String& broker = DEFAULT_MQTT_BROKER, int port = DEFAULT_MQTT_PORT);
  
  bool connect();
  void disconnect();
  void handleLoop();

  bool publishTelemetry(
    float upsTemp,
    float batteryTemp,
    bool isAcOnline,
    float batteryLevel,
    float voltage,
    float loadWatts,
    int runtimeMinutes,
    const float* cellVoltages = nullptr,
    uint8_t cellCount = 0,
    float currentAmps = 0.0f,
    uint16_t balancingMask = 0
  );

  bool publishEvent(const String& eventCode, const String& message, int remainingMinutes);
  bool publishStatus(bool isOnline, const String& ip = "");

  bool isConnected();
  void setCommandCallback(MqttCommandCallback callback);

private:
  WiFiClient _wifiClient;
  PubSubClient _mqttClient;

  String _macAddress;
  String _broker;
  int _port;
  String _clientId;

  String _topicTelemetry;
  String _topicEvents;
  String _topicStatus;
  String _topicCommands;

  unsigned long _lastReconnectAttempt;
  MqttCommandCallback _commandCallback;

  void onMqttMessage(char* topic, byte* payload, unsigned int length);
  void buildTopics();
};

#endif // MQTT_MANAGER_H
