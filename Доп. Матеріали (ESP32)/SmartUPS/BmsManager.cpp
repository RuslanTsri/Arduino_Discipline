#include "BmsManager.h"
#include <math.h>

BmsManager::BmsManager()
  : _eventQueue(nullptr),
    _mutex(nullptr),
    _lastUpdateMs(0),
    _lastCcIntegrateMs(0),
    _accumulatedAh(0.0f),
    _nominalCapacityAh(NOMINAL_CAPACITY_AH),
    _lastAcOnline(true),
    _sent30m(false),
    _sent15m(false),
    _sent10m(false),
    _sent5m(false) {
  memset(&_snapshot, 0, sizeof(_snapshot));
  _snapshot.isAcOnline = true;
  _snapshot.batteryLevel = 100.0f;
  _snapshot.packVoltage = 13.2f;
  _snapshot.runtimeMinutes = 180;
  _snapshot.upsTemp = 36.0f;
  _snapshot.batteryTemp = 27.5f;
}

bool BmsManager::init(QueueHandle_t eventQueue) {
  _eventQueue = eventQueue;
  _mutex = xSemaphoreCreateMutex();

  Serial.println(F("[BMS] Initializing BQ769x0 hardware subsystem on Core 1..."));

  bool ok = _afe.begin(
    BQ_I2C_ADDR_PRIMARY,
    BQ_I2C_SDA_PIN,
    BQ_I2C_SCL_PIN,
    BQ_ALERT_PIN,
    BQ_BOOT_TS1_PIN,
    DEFAULT_CELL_COUNT,
    SHUNT_RESISTOR_OHMS
  );

  // Configure AFE protection registers
  _afe.configureProtections(
    OV_PROTECT_MV,
    UV_PROTECT_MV,
    OCD_PROTECT_A,
    SCD_PROTECT_A
  );

  Serial.println(F("[BMS] Initializing INA3221 3-channel power monitor on Core 1..."));
  _ina.begin(
    INA3221_I2C_ADDR,
    INA_CH1_SHUNT_OHMS,
    INA_CH2_SHUNT_OHMS,
    INA_CH3_SHUNT_OHMS
  );

  _lastUpdateMs = millis();
  _lastCcIntegrateMs = millis();
  _accumulatedAh = _nominalCapacityAh; // Assume full pack on start

  updateRealTimeLoop();
  return ok;
}

void BmsManager::updateRealTimeLoop() {
  unsigned long now = millis();
  _lastUpdateMs = now;

  // 1. Read hardware/simulated measurements from BQ769x0 AFE and INA3221
  _afe.updateMeasurements();
  _ina.updateMeasurements();

  // 2. Coulomb counting integration (dt in hours)
  float dtHours = (float)(now - _lastCcIntegrateMs) / 3600000.0f;
  _lastCcIntegrateMs = now;
  float current = _afe.getCurrent();

  // Integrate passed charge: current > 0 charges, current < 0 discharges
  _accumulatedAh += current * dtHours;
  if (_accumulatedAh > _nominalCapacityAh) _accumulatedAh = _nominalCapacityAh;
  if (_accumulatedAh < 0.0f) _accumulatedAh = 0.0f;

  // 3. State-of-Charge & Runtime calculation
  calculateSocAndRuntime();

  // 4. Intelligent Cell Balancing
  evaluateBalancing();

  // 5. Hardware Faults & Threshold Alerts
  checkFaultsAndThresholds();

  // 6. Thread-safe snapshot update for Core 0
  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    _snapshot.packVoltage       = _afe.getPackVoltage();
    _snapshot.currentAmps       = _afe.getCurrent();

    // Prefer INA3221 Channel 3 (Load Out) for exact output power, fallback to V*I
    float loadWatts = _ina.getTotalLoadWatts();
    _snapshot.powerWatts        = (loadWatts > 0.05f) ? loadWatts : fabs(_snapshot.packVoltage * _snapshot.currentAmps);

    _snapshot.upsTemp           = _afe.getDieTemperature();
    _snapshot.batteryTemp       = _afe.getTemperature(0);
    _snapshot.balancingMask     = _afe.getBalancingStatus();
    _snapshot.cellCount         = _afe.getCellCount();
    _snapshot.isHardwarePresent = _afe.isHardwarePresent();
    _snapshot.isInaPresent      = _ina.isHardwarePresent();
    _snapshot.gridIna           = _ina.getInputGrid();
    _snapshot.batteryIna        = _ina.getBattery();
    _snapshot.loadIna           = _ina.getLoad();
    _snapshot.protections       = _afe.getActiveProtections();
    _snapshot.timestampMs       = now;

    for (uint8_t i = 0; i < _snapshot.cellCount; i++) {
      _snapshot.cellVoltages[i] = _afe.getCellVoltage(i);
    }
    xSemaphoreGive(_mutex);
  }
}

void BmsManager::calculateSocAndRuntime() {
  float vCellAvg = _afe.getPackVoltage() / (float)_afe.getCellCount();
  float current = _afe.getCurrent();

  // AC Grid online detection:
  // If INA3221 is present, use physical Channel 1 Input Bus Voltage (> 10V = Grid Online)
  // Otherwise heuristic: current >= -0.15A or simulated state
  bool isAc = false;
  if (_ina.isHardwarePresent()) {
    isAc = _ina.isGridPowerValid();
  } else if (_afe.isHardwarePresent()) {
    isAc = (current >= -0.15f);
  } else {
    isAc = _lastAcOnline;
  }

  // Calculate SoC percentage (0..100)
  // Combines Coulomb counter with voltage boundaries
  float socFromAh = (_accumulatedAh / _nominalCapacityAh) * 100.0f;

  // Voltage-based bounds for LiFePO4 / Li-ion
  float socFromV = 100.0f;
  if (vCellAvg <= 2.80f) socFromV = 0.0f;
  else if (vCellAvg <= 3.15f) socFromV = 10.0f + (vCellAvg - 2.80f) / (3.15f - 2.80f) * 10.0f;
  else if (vCellAvg <= 3.28f) socFromV = 20.0f + (vCellAvg - 3.15f) / (3.28f - 3.15f) * 50.0f;
  else if (vCellAvg <= 3.35f) socFromV = 70.0f + (vCellAvg - 3.28f) / (3.35f - 3.28f) * 20.0f;
  else socFromV = 90.0f + (vCellAvg - 3.35f) / (3.60f - 3.35f) * 10.0f;

  float finalSoc = (socFromAh * 0.70f) + (socFromV * 0.30f);
  if (finalSoc > 100.0f) finalSoc = 100.0f;
  if (finalSoc < 0.0f) finalSoc = 0.0f;

  // Remaining runtime estimation
  int remainingMins = 999;
  if (!isAc) {
    float dischargeAmps = fabs(current);
    if (dischargeAmps < 0.5f) dischargeAmps = 5.0f; // Default baseline load
    float remainingAh = _accumulatedAh;
    remainingMins = (int)((remainingAh / dischargeAmps) * 60.0f);
    if (remainingMins < 1) remainingMins = 1;
  }

  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    _snapshot.isAcOnline = isAc;
    _snapshot.batteryLevel = finalSoc;
    _snapshot.runtimeMinutes = remainingMins;
    xSemaphoreGive(_mutex);
  }
}

void BmsManager::evaluateBalancing() {
  uint8_t cells = _afe.getCellCount();
  if (cells < 2) return;

  float minV = 5.0f;
  float maxV = 0.0f;
  for (uint8_t i = 0; i < cells; i++) {
    float v = _afe.getCellVoltage(i);
    if (v < minV) minV = v;
    if (v > maxV) maxV = v;
  }

  uint16_t balanceMask = 0;
  float deltaMv = (maxV - minV) * 1000.0f;

  // Balance only during charging or high SoC when delta exceeds threshold
  if (deltaMv >= BALANCING_DIFF_MV && maxV >= (BALANCING_MIN_CELL_MV / 1000.0f)) {
    for (uint8_t i = 0; i < cells; i++) {
      if ((_afe.getCellVoltage(i) - minV) * 1000.0f >= (BALANCING_DIFF_MV / 2)) {
        balanceMask |= (1 << i);
      }
    }
  }

  _afe.setCellBalancing(balanceMask);
}

void BmsManager::checkFaultsAndThresholds() {
  bool currentAc = _snapshot.isAcOnline;
  int remaining = _snapshot.runtimeMinutes;

  // 1. Detect Power Mode Transition (AC Grid <-> Battery)
  if (currentAc != _lastAcOnline) {
    _lastAcOnline = currentAc;
    postEvent(
      BmsEventType::POWER_MODE_CHANGED,
      currentAc ? "Мережа 220V відновлена" : "Зникло 220V! Перехід на АКБ",
      remaining
    );
    // Reset threshold flags on return to AC
    if (currentAc) {
      _sent30m = _sent15m = _sent10m = _sent5m = false;
    }
  }

  // 2. Battery Countdown Thresholds
  if (!currentAc) {
    if (remaining <= 5 && !_sent5m) {
      _sent5m = true;
      postEvent(BmsEventType::THRESHOLD_ALERT_5M, "Критичний рівень АКБ: залишилось 5 хв!", 5);
    } else if (remaining <= 10 && !_sent10m) {
      _sent10m = true;
      postEvent(BmsEventType::THRESHOLD_ALERT_10M, "Увага! Залишилось 10 хв автономної роботи", 10);
    } else if (remaining <= 15 && !_sent15m) {
      _sent15m = true;
      postEvent(BmsEventType::THRESHOLD_ALERT_15M, "Залишилось 15 хв роботи від АКБ", 15);
    } else if (remaining <= 30 && !_sent30m) {
      _sent30m = true;
      postEvent(BmsEventType::THRESHOLD_ALERT_30M, "Залишилось 30 хв роботи від АКБ", 30);
    }
  }

  // 3. Hardware Fault Protections
  BqProtections p = _afe.getActiveProtections();
  if (p.overvoltage || p.undervoltage || p.overcurrentDischarge || p.shortCircuitDischarge || p.deviceFault) {
    char faultDesc[64] = "Аварія BMS: ";
    if (p.overvoltage) strcat(faultDesc, "Перенапруга (OV) ");
    if (p.undervoltage) strcat(faultDesc, "Розряд (UV) ");
    if (p.overcurrentDischarge) strcat(faultDesc, "Струм (OCD) ");
    if (p.shortCircuitDischarge) strcat(faultDesc, "К.З. (SCD) ");
    if (p.deviceFault) strcat(faultDesc, "Помилка чіпа ");

    postEvent(BmsEventType::FAULT_TRIGGERED, faultDesc, remaining);
  }
}

void BmsManager::postEvent(BmsEventType type, const char* desc, int remainingMins) {
  if (!_eventQueue) return;

  BmsEvent ev;
  ev.type = type;
  ev.isAcOnline = _snapshot.isAcOnline;
  ev.remainingMinutes = remainingMins;
  strncpy(ev.description, desc, sizeof(ev.description) - 1);
  ev.description[sizeof(ev.description) - 1] = '\0';

  // Non-blocking post to queue from Core 1
  xQueueSend(_eventQueue, &ev, 0);
}

BmsTelemetrySnapshot BmsManager::getSnapshot() {
  BmsTelemetrySnapshot copy;
  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    copy = _snapshot;
    xSemaphoreGive(_mutex);
  } else {
    copy = _snapshot;
  }
  return copy;
}

void BmsManager::setAcOnlineOverride(bool isAcOnline) {
  _lastAcOnline = !isAcOnline; // Force transition trigger
  _afe.simSetAcOnline(isAcOnline);
  _ina.simSetGridActive(isAcOnline);
  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    _snapshot.isAcOnline = isAcOnline;
    xSemaphoreGive(_mutex);
  }
}

void BmsManager::togglePowerMode() {
  setAcOnlineOverride(!_snapshot.isAcOnline);
}

void BmsManager::setSimulatedRuntime(int minutes) {
  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    _snapshot.runtimeMinutes = minutes;
    xSemaphoreGive(_mutex);
  }
  // Check triggers
  _sent30m = minutes > 30;
  _sent15m = minutes > 15;
  _sent10m = minutes > 10;
  _sent5m  = minutes > 5;
  checkFaultsAndThresholds();
}

void BmsManager::setSimulatedSoC(float percent) {
  _accumulatedAh = (_nominalCapacityAh * percent) / 100.0f;
  _afe.simSetBatteryLevel(percent);
  if (_mutex && xSemaphoreTake(_mutex, pdMS_TO_TICKS(10)) == pdTRUE) {
    _snapshot.batteryLevel = percent;
    xSemaphoreGive(_mutex);
  }
}

void BmsManager::clearHardwareFaults() {
  _afe.clearFaults();
}

void BmsManager::toggleFet(bool isDsg, bool state) {
  if (isDsg) _afe.setDsg(state);
  else _afe.setChg(state);
}
