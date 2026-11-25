#ifndef LED_INDICATOR_H
#define LED_INDICATOR_H

#include <Arduino.h>

enum class LedMode {
  OFF,
  ON,
  BLINK_SLOW,   // ~1000 ms (підключення / робота від АКБ)
  BLINK_MEDIUM, // ~500 ms (обмін даними)
  BLINK_FAST    // ~150-200 ms (очікування BLE / критичний стан)
};

class LedIndicator {
public:
  LedIndicator(uint8_t pinBlue, uint8_t pinRed);

  void init();
  void update();

  // Керування режимами індикаторів
  void setBlueMode(LedMode mode);
  void setRedMode(LedMode mode);

  // Зручні високорівневі методи встановлення стану
  void setWaitingBleProvisioning();
  void setBleConnected();
  void setConnectingWifi();
  void setNormalAcGrid();
  void setBatteryMode(bool isCritical = false);
  void setErrorState();

private:
  uint8_t _pinBlue;
  uint8_t _pinRed;

  LedMode _blueMode;
  LedMode _redMode;

  unsigned long _lastToggleBlue;
  unsigned long _lastToggleRed;

  bool _stateBlue;
  bool _stateRed;

  void handleBlink(uint8_t pin, LedMode mode, unsigned long& lastToggle, bool& state);
  unsigned long getIntervalForMode(LedMode mode);
};

#endif // LED_INDICATOR_H
