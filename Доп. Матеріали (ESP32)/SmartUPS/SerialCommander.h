#ifndef SERIAL_COMMANDER_H
#define SERIAL_COMMANDER_H

#include <Arduino.h>
#include <functional>

class BmsManager;
class WifiManager;
class MqttManager;
class BleManager;
class StorageManager;

class SerialCommander {
public:
  SerialCommander();

  void init(
    BmsManager* bms,
    WifiManager* wifi,
    MqttManager* mqtt,
    BleManager* ble,
    StorageManager* storage,
    std::function<void()> onPublishTelemetry
  );

  void handleLoop();
  void printHelp();

private:
  BmsManager* _bms;
  WifiManager* _wifi;
  MqttManager* _mqtt;
  BleManager* _ble;
  StorageManager* _storage;
  std::function<void()> _onPublishTelemetry;

  void executeCommand(char cmd);
  void printStatus();
  void printCellVoltages();
  void printInaTelemetry();
};

#endif // SERIAL_COMMANDER_H
