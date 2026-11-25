#include "Ina3221.h"

Ina3221::Ina3221()
  : _i2cAddr(0x40),
    _isHardwarePresent(false),
    _simGridActive(true),
    _simLoadWatts(45.0f)
{
  _shuntOhms[0] = 0.010f;
  _shuntOhms[1] = 0.005f;
  _shuntOhms[2] = 0.010f;

  memset(&_ch1, 0, sizeof(_ch1));
  memset(&_ch2, 0, sizeof(_ch2));
  memset(&_ch3, 0, sizeof(_ch3));
}

bool Ina3221::begin(uint8_t i2cAddr, float ch1ShuntOhms, float ch2ShuntOhms, float ch3ShuntOhms) {
  _i2cAddr = i2cAddr;
  _shuntOhms[0] = (ch1ShuntOhms > 0.0001f) ? ch1ShuntOhms : 0.010f;
  _shuntOhms[1] = (ch2ShuntOhms > 0.0001f) ? ch2ShuntOhms : 0.005f;
  _shuntOhms[2] = (ch3ShuntOhms > 0.0001f) ? ch3ShuntOhms : 0.010f;

  Serial.printf("[INA3221] Probing I2C at 0x%02X...\n", _i2cAddr);

  uint16_t mfgId = 0;
  uint16_t dieId = 0;

  if (readRegister(InaReg::MANUFACTURER_ID, mfgId) && readRegister(InaReg::DIE_ID, dieId)) {
    if (mfgId == 0x5449 && dieId == 0x3220) {
      _isHardwarePresent = true;
      Serial.printf("[INA3221] Hardware DETECTED! (Mfg ID: 0x%04X 'TI', Die ID: 0x%04X)\n", mfgId, dieId);

      // Default configuration:
      // Bit 15: Reset (0)
      // Bit 14-12: Channel Enables (CH1=1, CH2=1, CH3=1) -> 0x7000
      // Bit 11-9: Averaging mode (000 = 1 sample, 001 = 4 samples, 010 = 16 samples) -> 0x0200 (16 samples)
      // Bit 8-6: VBUS Conversion time (100 = 1.1ms) -> 0x0100
      // Bit 5-3: VSHUNT Conversion time (100 = 1.1ms) -> 0x0020
      // Bit 2-0: Mode (111 = Shunt and Bus Continuous) -> 0x0007
      // Value: 0b0111 0010 0110 0111 = 0x7267 (or standard default 0x7127 with 1 avg)
      uint16_t config = 0x7267; // 16 samples averaging for smooth clean telemetry
      writeRegister(InaReg::CONFIGURATION, config);
      return true;
    } else {
      Serial.printf("[INA3221] ID mismatch (Got Mfg: 0x%04X, Die: 0x%04X). Falling back to emulation.\n", mfgId, dieId);
    }
  } else {
    Serial.println("[INA3221] No hardware response on I2C. Running in EMULATION mode.");
  }

  _isHardwarePresent = false;
  updateSimulation();
  return false;
}

bool Ina3221::updateMeasurements() {
  if (!_isHardwarePresent) {
    updateSimulation();
    return true;
  }

  uint16_t rawVshunt = 0;
  uint16_t rawVbus = 0;

  // --- Channel 1: Input Grid / Charger ---
  if (readRegister(InaReg::CH1_BUS_VOLTAGE, rawVbus) && readRegister(InaReg::CH1_SHUNT_VOLTAGE, rawVshunt)) {
    // Bus voltage: Bits 15-3 are value, bits 2-0 are zero. LSB = 8 mV
    _ch1.busVoltage = (int16_t)rawVbus * 0.001f; // Since bits 2..0 are 0, (raw >> 3) * 0.008V == raw * 0.001V
    // Shunt voltage: Bits 15-3 signed 2's complement. LSB = 40 uV (0.04 mV)
    int16_t sVal = (int16_t)rawVshunt; // Bits 2..0 are zero, so sVal >> 3 * 0.040 mV == sVal * 0.005 mV
    _ch1.shuntVoltage = (float)sVal * 0.005f; // in mV
    _ch1.currentAmps = (_ch1.shuntVoltage / 1000.0f) / _shuntOhms[0];
    if (_ch1.currentAmps < 0.0f && _ch1.busVoltage < 2.0f) _ch1.currentAmps = 0.0f; // clean noise
    _ch1.powerWatts = _ch1.busVoltage * _ch1.currentAmps;
  }

  // --- Channel 2: Battery Rail ---
  if (readRegister(InaReg::CH2_BUS_VOLTAGE, rawVbus) && readRegister(InaReg::CH2_SHUNT_VOLTAGE, rawVshunt)) {
    _ch2.busVoltage = (int16_t)rawVbus * 0.001f;
    int16_t sVal = (int16_t)rawVshunt;
    _ch2.shuntVoltage = (float)sVal * 0.005f;
    _ch2.currentAmps = (_ch2.shuntVoltage / 1000.0f) / _shuntOhms[1];
    _ch2.powerWatts = _ch2.busVoltage * _ch2.currentAmps;
  }

  // --- Channel 3: Output Load Rail ---
  if (readRegister(InaReg::CH3_BUS_VOLTAGE, rawVbus) && readRegister(InaReg::CH3_SHUNT_VOLTAGE, rawVshunt)) {
    _ch3.busVoltage = (int16_t)rawVbus * 0.001f;
    int16_t sVal = (int16_t)rawVshunt;
    _ch3.shuntVoltage = (float)sVal * 0.005f;
    _ch3.currentAmps = (_ch3.shuntVoltage / 1000.0f) / _shuntOhms[2];
    if (_ch3.currentAmps < 0.02f) _ch3.currentAmps = 0.0f; // noise floor
    _ch3.powerWatts = _ch3.busVoltage * _ch3.currentAmps;
  }

  return true;
}

const InaChannelData& Ina3221::getChannel(uint8_t channel) const {
  switch (channel) {
    case 1: return _ch1;
    case 2: return _ch2;
    case 3: return _ch3;
    default: return _ch1;
  }
}

bool Ina3221::isGridPowerValid() const {
  // Input voltage > 10.0V indicates AC adapter is connected and delivering power
  return _ch1.busVoltage > 10.0f;
}

float Ina3221::getTotalLoadWatts() const {
  return _ch3.powerWatts;
}

void Ina3221::simSetGridActive(bool active) {
  _simGridActive = active;
}

void Ina3221::simSetLoadWatts(float watts) {
  _simLoadWatts = (watts >= 0.0f) ? watts : 0.0f;
}

void Ina3221::updateSimulation() {
  static uint32_t step = 0;
  step++;

  // Add realistic small jitter (+/- 0.02V, +/- 0.5W)
  float jitterV = (float)((step % 7) - 3) * 0.01f;
  float jitterW = (float)((step % 5) - 2) * 0.4f;

  // CH1: Grid Input Rail
  if (_simGridActive) {
    _ch1.busVoltage = 19.2f + jitterV; // Standard 19V laptop/UPS power adapter
    // If battery is charging, grid supplies charging + load
    float gridCurrent = ((_simLoadWatts + 25.0f) / _ch1.busVoltage);
    _ch1.currentAmps = gridCurrent;
    _ch1.shuntVoltage = gridCurrent * _shuntOhms[0] * 1000.0f;
    _ch1.powerWatts = _ch1.busVoltage * _ch1.currentAmps;
  } else {
    _ch1.busVoltage = 0.05f;
    _ch1.currentAmps = 0.0f;
    _ch1.shuntVoltage = 0.0f;
    _ch1.powerWatts = 0.0f;
  }

  // CH2: Battery Pack Rail (Simulated 3S / 4S pack around 12.6V - 14.8V)
  _ch2.busVoltage = 12.4f + jitterV;
  if (_simGridActive) {
    // Battery is charging
    _ch2.currentAmps = 2.0f; // +2A into battery
  } else {
    // Battery is discharging into load (assuming 90% inverter/buck efficiency)
    _ch2.currentAmps = -(_simLoadWatts / 0.90f) / _ch2.busVoltage;
  }
  _ch2.shuntVoltage = _ch2.currentAmps * _shuntOhms[1] * 1000.0f;
  _ch2.powerWatts = _ch2.busVoltage * fabsf(_ch2.currentAmps);

  // CH3: Output Load Rail (e.g. 12V or 220V inverter DC side at 12V)
  _ch3.busVoltage = 12.05f + jitterV * 0.5f;
  float actualLoadW = _simLoadWatts + jitterW;
  if (actualLoadW < 0.0f) actualLoadW = 0.0f;
  _ch3.currentAmps = actualLoadW / _ch3.busVoltage;
  _ch3.shuntVoltage = _ch3.currentAmps * _shuntOhms[2] * 1000.0f;
  _ch3.powerWatts = actualLoadW;
}

bool Ina3221::writeRegister(uint8_t reg, uint16_t value) {
  Wire.beginTransmission(_i2cAddr);
  Wire.write(reg);
  Wire.write((uint8_t)(value >> 8));   // MSB first
  Wire.write((uint8_t)(value & 0xFF)); // LSB
  return (Wire.endTransmission() == 0);
}

bool Ina3221::readRegister(uint8_t reg, uint16_t& value) {
  Wire.beginTransmission(_i2cAddr);
  Wire.write(reg);
  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  uint8_t bytesReceived = Wire.requestFrom(_i2cAddr, (uint8_t)2);
  if (bytesReceived == 2) {
    uint8_t msb = Wire.read();
    uint8_t lsb = Wire.read();
    value = ((uint16_t)msb << 8) | lsb;
    return true;
  }
  return false;
}
