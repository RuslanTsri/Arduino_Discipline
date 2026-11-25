#include "LedIndicator.h"

LedIndicator::LedIndicator(uint8_t pinBlue, uint8_t pinRed)
    : _pinBlue(pinBlue),
      _pinRed(pinRed),
      _blueMode(LedMode::OFF),
      _redMode(LedMode::OFF),
      _lastToggleBlue(0),
      _lastToggleRed(0),
      _stateBlue(false),
      _stateRed(false) {}

void LedIndicator::init() {
  pinMode(_pinBlue, OUTPUT);
  pinMode(_pinRed, OUTPUT);

  digitalWrite(_pinBlue, LOW);
  digitalWrite(_pinRed, LOW);

  // Стартовий тест світлодіодів (миготіння)
  digitalWrite(_pinBlue, HIGH);
  digitalWrite(_pinRed, HIGH);
  delay(150);
  digitalWrite(_pinBlue, LOW);
  digitalWrite(_pinRed, LOW);
}

void LedIndicator::setBlueMode(LedMode mode) {
  if (_blueMode == mode) return;
  _blueMode = mode;
  if (mode == LedMode::OFF) {
    _stateBlue = false;
    digitalWrite(_pinBlue, LOW);
  } else if (mode == LedMode::ON) {
    _stateBlue = true;
    digitalWrite(_pinBlue, HIGH);
  }
}

void LedIndicator::setRedMode(LedMode mode) {
  if (_redMode == mode) return;
  _redMode = mode;
  if (mode == LedMode::OFF) {
    _stateRed = false;
    digitalWrite(_pinRed, LOW);
  } else if (mode == LedMode::ON) {
    _stateRed = true;
    digitalWrite(_pinRed, HIGH);
  }
}

unsigned long LedIndicator::getIntervalForMode(LedMode mode) {
  switch (mode) {
    case LedMode::BLINK_FAST:   return 180;
    case LedMode::BLINK_MEDIUM: return 500;
    case LedMode::BLINK_SLOW:   return 1000;
    default:                    return 1000;
  }
}

void LedIndicator::handleBlink(uint8_t pin, LedMode mode, unsigned long& lastToggle, bool& state) {
  if (mode == LedMode::OFF || mode == LedMode::ON) return;

  unsigned long now = millis();
  unsigned long interval = getIntervalForMode(mode);

  if (now - lastToggle >= interval) {
    lastToggle = now;
    state = !state;
    digitalWrite(pin, state ? HIGH : LOW);
  }
}

void LedIndicator::update() {
  handleBlink(_pinBlue, _blueMode, _lastToggleBlue, _stateBlue);
  handleBlink(_pinRed, _redMode, _lastToggleRed, _stateRed);
}

// 1. Очікування налаштування по BLE: Синій часто блимає, Червоний вимкнено
void LedIndicator::setWaitingBleProvisioning() {
  setBlueMode(LedMode::BLINK_FAST);
  setRedMode(LedMode::OFF);
}

// 2. Телефон підключений по BLE: Синій світиться постійно, Червоний вимкнено
void LedIndicator::setBleConnected() {
  setBlueMode(LedMode::ON);
  setRedMode(LedMode::OFF);
}

// 3. Підключення до Wi-Fi: Синій спокійно блимає, Червоний вимкнено
void LedIndicator::setConnectingWifi() {
  setBlueMode(LedMode::BLINK_MEDIUM);
  setRedMode(LedMode::OFF);
}

// 4. Нормальна робота (220V мережа активна): Синій світиться постійно, Червоний вимкнено
void LedIndicator::setNormalAcGrid() {
  setBlueMode(LedMode::ON);
  setRedMode(LedMode::OFF);
}

// 5. Робота від акумулятора (Аварія 220V): Червоний блимає
void LedIndicator::setBatteryMode(bool isCritical) {
  setBlueMode(LedMode::OFF);
  if (isCritical) {
    setRedMode(LedMode::BLINK_FAST); // Критичний розряд (< 15% або < 10 хв)
  } else {
    setRedMode(LedMode::BLINK_SLOW); // Звичайний розряд від АКБ
  }
}

// 6. Помилка зв'язку / збою: Червоний світиться постійно
void LedIndicator::setErrorState() {
  setBlueMode(LedMode::OFF);
  setRedMode(LedMode::ON);
}
