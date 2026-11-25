#ifndef BMS_MANAGER_H
#define BMS_MANAGER_H

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include "Bq769x0.h"
#include "Ina3221.h"
#include "Config.h"

// Snapshot of all BMS telemetry for thread-safe access from other cores
struct BmsTelemetrySnapshot {
  float packVoltage;          // Total battery voltage (Volts)
  float currentAmps;          // Pack current (+: Charge, -: Discharge)
  float powerWatts;           // Active power consumption (Watts)
  float batteryLevel;         // State of Charge % (0.0 - 100.0)
  float upsTemp;              // Electronics / Inverter Temp (°C)
  float batteryTemp;          // Battery Cells Temp (°C)
  bool isAcOnline;            // True: Grid 220V active, False: Battery mode
  int runtimeMinutes;         // Remaining runtime under current load
  uint16_t balancingMask;     // Bitmask of cells currently being balanced
  uint8_t cellCount;          // Number of cells in series
  float cellVoltages[15];     // Individual cell voltages
  bool isHardwarePresent;     // True if physical BQ769x0 is connected
  bool isInaPresent;          // True if physical INA3221 is connected
  InaChannelData gridIna;     // INA3221 CH1: Grid / Charger rail
  InaChannelData batteryIna;  // INA3221 CH2: Battery pack rail
  InaChannelData loadIna;     // INA3221 CH3: Output Load (True Watts)
  BqProtections protections;  // Active hardware faults
  unsigned long timestampMs;  // Measurement timestamp
};

// Event types sent from Core 1 (BMS) to Core 0 (Network)
enum class BmsEventType {
  POWER_MODE_CHANGED,         // AC Grid lost or restored
  THRESHOLD_ALERT_30M,        // 30 min runtime remaining
  THRESHOLD_ALERT_15M,        // 15 min runtime remaining
  THRESHOLD_ALERT_10M,        // 10 min runtime remaining
  THRESHOLD_ALERT_5M,         // 5 min runtime remaining
  FAULT_TRIGGERED,            // Hardware protection tripped (OV/UV/OCD/SCD)
  BALANCING_STARTED,          // Cell balancing activated
  BALANCING_STOPPED           // Cell balancing finished
};

struct BmsEvent {
  BmsEventType type;
  bool isAcOnline;
  int remainingMinutes;
  char description[64];
};

class BmsManager {
public:
  BmsManager();

  // Initializes BQ769x0 hardware and FreeRTOS synchronization primitives
  bool init(QueueHandle_t eventQueue);

  // Periodic real-time update loop (runs on Core 1)
  void updateRealTimeLoop();

  // Thread-safe snapshot copy for Core 0 (MQTT / BLE / Web telemetry)
  BmsTelemetrySnapshot getSnapshot();

  // Manual commands & overrides (thread-safe)
  void setAcOnlineOverride(bool isAcOnline);
  void togglePowerMode();
  void setSimulatedRuntime(int minutes);
  void setSimulatedSoC(float percent);
  void clearHardwareFaults();
  void toggleFet(bool isDsg, bool state);

  // Direct AFE and INA access
  Bq769x0& getAfe() { return _afe; }
  Ina3221& getIna() { return _ina; }

private:
  Bq769x0 _afe;
  Ina3221 _ina;
  QueueHandle_t _eventQueue;
  SemaphoreHandle_t _mutex;

  BmsTelemetrySnapshot _snapshot;

  unsigned long _lastUpdateMs;
  unsigned long _lastCcIntegrateMs;
  float _accumulatedAh;
  float _nominalCapacityAh;

  bool _lastAcOnline;
  bool _sent30m;
  bool _sent15m;
  bool _sent10m;
  bool _sent5m;

  void calculateSocAndRuntime();
  void evaluateBalancing();
  void checkFaultsAndThresholds();
  void postEvent(BmsEventType type, const char* desc, int remainingMins);
};

#endif // BMS_MANAGER_H
