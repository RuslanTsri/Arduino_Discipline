#include "Bq769x0.h"

Bq769x0::Bq769x0()
  : _i2cAddr(0x08),
    _sdaPin(21),
    _sclPin(22),
    _alertPin(19),
    _bootPin(5),
    _cellCount(4),
    _shuntOhms(0.005f),
    _chipType(BqChipType::SIMULATED),
    _isHardwarePresent(false),
    _chgEnabled(true),
    _dsgEnabled(true),
    _adcGain_uV(380),
    _adcOffset_mV(0),
    _packVoltage(13.2f),
    _currentAmps(0.0f),
    _dieTemp(28.0f),
    _sysStat(0),
    _balancingMask(0),
    _simAcOnline(true),
    _simBatteryLevelPct(95.0f) {
  for (int i = 0; i < 15; i++) {
    _cellVoltages[i] = 3.30f;
  }
  _temperatures[0] = 27.5f;
  _temperatures[1] = 28.0f;
  _temperatures[2] = 27.0f;
}

bool Bq769x0::begin(uint8_t primaryI2cAddr,
                    int sdaPin,
                    int sclPin,
                    int alertPin,
                    int bootPin,
                    uint8_t cellCount,
                    float shuntResistanceOhms) {
  _i2cAddr = primaryI2cAddr;
  _sdaPin = sdaPin;
  _sclPin = sclPin;
  _alertPin = alertPin;
  _bootPin = bootPin;
  _cellCount = (cellCount > 15) ? 15 : ((cellCount < 3) ? 3 : cellCount);
  _shuntOhms = shuntResistanceOhms <= 0.0f ? 0.005f : shuntResistanceOhms;

  if (_alertPin >= 0) {
    pinMode(_alertPin, INPUT);
  }
  if (_bootPin >= 0) {
    pinMode(_bootPin, OUTPUT);
    digitalWrite(_bootPin, LOW);
  }

  // Initialize I2C Bus on configured pins
  Wire.begin(_sdaPin, _sclPin, 100000);
  Wire.setTimeOut(50); // 50 ms timeout

  // Send boot pulse on TS1 pin to wake up BQ769x0 from SHIP mode if needed
  wakeUp();

  // Probe primary I2C address (0x08)
  Serial.printf("[BQ769x0] Probing I2C address 0x%02X on SDA:%d SCL:%d...\n", _i2cAddr, _sdaPin, _sclPin);
  if (probeI2cAddress(_i2cAddr)) {
    _isHardwarePresent = true;
  } else {
    // Try secondary address 0x18 (used on BQ769x06 / BQ769x07)
    Serial.println(F("[BQ769x0] Primary address NACK, probing alternate address 0x18..."));
    if (probeI2cAddress(0x18)) {
      _i2cAddr = 0x18;
      _isHardwarePresent = true;
    }
  }

  if (_isHardwarePresent) {
    Serial.printf("[BQ769x0] >> Physical TI BQ769x0 detected at 0x%02X! <<\n", _i2cAddr);
    
    // Determine chip family based on cell count
    if (_cellCount <= 5) {
      _chipType = BqChipType::BQ76920_3S_5S;
    } else if (_cellCount <= 10) {
      _chipType = BqChipType::BQ76930_6S_10S;
    } else {
      _chipType = BqChipType::BQ76940_9S_15S;
    }

    readCalibration();
    initAfeRegisters();
    clearFaults();
  } else {
    Serial.println(F("[BQ769x0] NOTE: Physical AFE not detected on I2C bus."));
    Serial.println(F("[BQ769x0] >> Seamlessly activating high-fidelity BQ769x0 Emulation Mode. <<"));
    _chipType = BqChipType::SIMULATED;
    _isHardwarePresent = false;
  }

  updateMeasurements();
  return true;
}

bool Bq769x0::probeI2cAddress(uint8_t addr) {
  Wire.beginTransmission(addr);
  byte error = Wire.endTransmission();
  return (error == 0);
}

bool Bq769x0::wakeUp() {
  if (_bootPin >= 0) {
    // Datasheet 7.5: tBOOT_max: 10us to 2000us pulse > 1VBOOT
    digitalWrite(_bootPin, HIGH);
    delayMicroseconds(1000);
    digitalWrite(_bootPin, LOW);
    delay(15); // Wait for tBOOTREADY (~10ms)
    return true;
  }
  return false;
}

bool Bq769x0::enterShipMode() {
  if (!_isHardwarePresent) return true;

  // Datasheet 8.4.2:
  // Write #1: SHUT_A = 0, SHUT_B = 1 (bits 1:0 -> 0x01)
  // Write #2: SHUT_A = 1, SHUT_B = 0 (bits 1:0 -> 0x02)
  uint8_t val = 0;
  readRegister(BqReg::SYS_CTRL1, val);
  val &= 0xFC;

  writeRegister(BqReg::SYS_CTRL1, val | 0x01);
  writeRegister(BqReg::SYS_CTRL1, val | 0x02);
  Serial.println(F("[BQ769x0] Sent SHIP mode command sequence"));
  return true;
}

void Bq769x0::readCalibration() {
  uint8_t g1 = 0, g2 = 0, off = 0;
  if (!readRegister(BqReg::ADCGAIN1, g1) ||
      !readRegister(BqReg::ADCGAIN2, g2) ||
      !readRegister(BqReg::ADCOFFSET, off)) {
    Serial.println(F("[BQ769x0] Warning: Failed to read factory trim from EEPROM, using defaults"));
    _adcGain_uV = 380;
    _adcOffset_mV = 0;
    return;
  }

  // GAIN = 365 uV/LSB + ADCGAIN<4:0> * 1 uV/LSB
  // ADCGAIN<4:3> in ADCGAIN1 (bits 3:2)
  // ADCGAIN<2:0> in ADCGAIN2 (bits 7:5)
  uint8_t gainBits = ((g1 & 0x0C) << 1) | ((g2 & 0xE0) >> 5);
  _adcGain_uV = 365 + gainBits;
  _adcOffset_mV = (int8_t)off;

  Serial.printf("[BQ769x0] Factory Calibration: GAIN = %u uV/LSB, OFFSET = %d mV\n",
                _adcGain_uV, _adcOffset_mV);
}

void Bq769x0::initAfeRegisters() {
  // 1. SYS_CTRL1: Enable 14-bit ADC and set TEMP_SEL = 1 (External Thermistors)
  writeRegister(BqReg::SYS_CTRL1, 0x18); // ADC_EN=1, TEMP_SEL=1

  // 2. SYS_CTRL2: Enable continuous Coulomb Counter (CC_EN=1) and Power FETs (DSG_ON=1, CHG_ON=1)
  writeRegister(BqReg::SYS_CTRL2, 0x43); // CC_EN=1, DSG_ON=1, CHG_ON=1

  // 3. CC_CFG (0x0B): Must be programmed to 0x19 upon device startup (Datasheet 8.5.1)
  writeRegister(BqReg::CC_CFG, 0x19);

  // 4. Default Protections (PROTECT1, PROTECT2, PROTECT3)
  // PROTECT1: RSNS=1 (high range), SCD_DELAY=100us (0x01), SCD_THRESH=111mV (0x03) -> 0x8B
  writeRegister(BqReg::PROTECT1, 0x8B);

  // PROTECT2: OCD_DELAY=320ms (0x05), OCD_THRESH=75mV (0x0B) -> 0x5B
  writeRegister(BqReg::PROTECT2, 0x5B);

  // PROTECT3: UV_DELAY=4s (0x01), OV_DELAY=2s (0x01) -> 0x50
  writeRegister(BqReg::PROTECT3, 0x50);

  Serial.println(F("[BQ769x0] Initialized hardware registers (ADC, CC, FETs, Protections)"));
}

bool Bq769x0::configureProtections(uint16_t ovMv, uint16_t uvMv, float ocdAmps, float scdAmps) {
  if (!_isHardwarePresent) return true;

  // OV Trip mapping (middle 8 bits of 14-bit ADC, upper 2 MSB '10', lower 4 LSB '1000')
  uint32_t ovFullAdc = ((ovMv - _adcOffset_mV) * 1000UL) / _adcGain_uV;
  uint8_t ovTripReg = (ovFullAdc >> 4) & 0xFF;
  writeRegister(BqReg::OV_TRIP, ovTripReg);

  // UV Trip mapping (middle 8 bits of 14-bit ADC, upper 2 MSB '01', lower 4 LSB '0000')
  uint32_t uvFullAdc = ((uvMv - _adcOffset_mV) * 1000UL) / _adcGain_uV;
  uint8_t uvTripReg = (uvFullAdc >> 4) & 0xFF;
  writeRegister(BqReg::UV_TRIP, uvTripReg);

  Serial.printf("[BQ769x0] Protection thresholds programmed: OV=%u mV (0x%02X), UV=%u mV (0x%02X)\n",
                ovMv, ovTripReg, uvMv, uvTripReg);
  return true;
}

bool Bq769x0::updateMeasurements() {
  if (!_isHardwarePresent) {
    updateSimulation();
    return true;
  }

  // 1. Read System Status (SYS_STAT)
  readRegister(BqReg::SYS_STAT, _sysStat);

  // 2. Read cell voltages (VC1 to VCn, 2 bytes per cell, atomic block read)
  // Registers 0x0C to 0x29
  uint8_t regCount = _cellCount * 2;
  uint8_t buffer[32];
  if (readBlock(BqReg::VC1_HI, buffer, regCount)) {
    float sumV = 0.0f;
    for (int i = 0; i < _cellCount; i++) {
      uint16_t rawAdc = ((uint16_t)(buffer[i * 2] & 0x3F) << 8) | buffer[i * 2 + 1];
      // V(cell) = GAIN * rawADC + OFFSET
      float cellVolts = ((float)_adcGain_uV * (float)rawAdc / 1000.0f + (float)_adcOffset_mV) / 1000.0f;
      _cellVoltages[i] = cellVolts;
      sumV += cellVolts;
    }

    // 3. Read 16-bit Pack Voltage from BAT_HI / BAT_LO (0x2A, 0x2B)
    uint8_t batBuf[2];
    if (readBlock(BqReg::BAT_HI, batBuf, 2)) {
      uint16_t rawBat = ((uint16_t)batBuf[0] << 8) | batBuf[1];
      // V(BAT) = 4 * GAIN * ADC + (#Cells * OFFSET)
      _packVoltage = (4.0f * (float)_adcGain_uV * (float)rawBat / 1000.0f + (_cellCount * (float)_adcOffset_mV)) / 1000.0f;
    } else {
      _packVoltage = sumV;
    }
  }

  // 4. Read Coulomb Counter (CC_HI / CC_LO, 0x32, 0x33)
  if (_sysStat & BqStatBits::CC_READY) {
    uint8_t ccBuf[2];
    if (readBlock(BqReg::CC_HI, ccBuf, 2)) {
      int16_t rawCc = ((int16_t)ccBuf[0] << 8) | ccBuf[1];
      // Current = (rawCC * 8.44 uV) / Rsns
      float voltageDropVolts = (float)rawCc * 8.44e-6f;
      _currentAmps = voltageDropVolts / _shuntOhms;

      // Clear CC_READY bit by writing 1 to it
      writeRegister(BqReg::SYS_STAT, BqStatBits::CC_READY);
    }
  }

  // 5. Read External Thermistor / Die Temp
  uint8_t tsBuf[2];
  if (readBlock(BqReg::TS1_HI, tsBuf, 2)) {
    uint16_t rawTs = ((uint16_t)(tsBuf[0] & 0x3F) << 8) | tsBuf[1];
    float vTs = (float)rawTs * 382.0e-6f;
    // 103AT NTC: Rts = (10000 * Vts) / (3.3 - Vts)
    if (vTs < 3.25f && vTs > 0.05f) {
      float rTs = (10000.0f * vTs) / (3.3f - vTs);
      // Steinhart-Hart / Beta approximation (Beta = 3435 K for 103AT)
      float tempK = 1.0f / ((1.0f / 298.15f) + (1.0f / 3435.0f) * log(rTs / 10000.0f));
      _temperatures[0] = tempK - 273.15f;
    }
  }

  // Read Die Temperature
  uint8_t ctrl1 = 0;
  readRegister(BqReg::SYS_CTRL1, ctrl1);
  if ((ctrl1 & (1 << 3)) == 0) { // If TEMP_SEL is 0 (Die Temp)
    if (readBlock(BqReg::TS1_HI, tsBuf, 2)) {
      uint16_t rawDie = ((uint16_t)(tsBuf[0] & 0x3F) << 8) | tsBuf[1];
      float vDie = (float)rawDie * 382.0e-6f;
      // TEMPDIE = 25 - ((vDie - 1.200) / 0.0042)
      _dieTemp = 25.0f - ((vDie - 1.200f) / 0.0042f);
    }
  }

  return true;
}

void Bq769x0::updateSimulation() {
  // Realistic simulation of pack metrics based on load and AC grid status
  float baseCell = _simAcOnline ? 3.35f : (2.95f + (_simBatteryLevelPct / 100.0f) * 0.40f);

  _packVoltage = 0.0f;
  for (int i = 0; i < _cellCount; i++) {
    // Slight delta between cells for realistic balancing evaluation (~5-12 mV)
    float delta = ((i % 3) == 1) ? 0.008f : (((i % 2) == 0) ? -0.006f : 0.002f);
    _cellVoltages[i] = baseCell + delta;
    _packVoltage += _cellVoltages[i];
  }

  if (_simAcOnline) {
    // Floating charge current (~1.2A)
    _currentAmps = 1.25f;
    _temperatures[0] = 27.2f;
    _dieTemp = 31.5f;
  } else {
    // Discharge current under load (~ -10A)
    _currentAmps = -9.85f;
    _temperatures[0] = 29.8f;
    _dieTemp = 38.0f;
  }
}

float Bq769x0::getCellVoltage(uint8_t cellIndex) const {
  if (cellIndex < _cellCount) {
    return _cellVoltages[cellIndex];
  }
  return 0.0f;
}

float Bq769x0::getPackVoltage() const {
  return _packVoltage;
}

float Bq769x0::getCurrent() const {
  return _currentAmps;
}

float Bq769x0::getTemperature(uint8_t sensorIndex) const {
  if (sensorIndex < 3) return _temperatures[sensorIndex];
  return 25.0f;
}

float Bq769x0::getDieTemperature() const {
  return _dieTemp;
}

BqProtections Bq769x0::getActiveProtections() const {
  BqProtections p;
  p.overvoltage           = (_sysStat & BqStatBits::OV) != 0;
  p.undervoltage          = (_sysStat & BqStatBits::UV) != 0;
  p.overcurrentDischarge  = (_sysStat & BqStatBits::OCD) != 0;
  p.shortCircuitDischarge = (_sysStat & BqStatBits::SCD) != 0;
  p.deviceFault           = (_sysStat & BqStatBits::DEVICE_XREADY) != 0;
  p.alertOverride         = (_sysStat & BqStatBits::OVRD_ALERT) != 0;
  return p;
}

bool Bq769x0::clearFaults(uint8_t faultMask) {
  if (!_isHardwarePresent) {
    _sysStat = 0;
    return true;
  }
  // Writing '1' to status bits clears them
  return writeRegister(BqReg::SYS_STAT, faultMask);
}

bool Bq769x0::setChg(bool enable) {
  _chgEnabled = enable;
  if (!_isHardwarePresent) return true;

  uint8_t ctrl2 = 0;
  readRegister(BqReg::SYS_CTRL2, ctrl2);
  if (enable) ctrl2 |= (1 << 0);
  else ctrl2 &= ~(1 << 0);
  return writeRegister(BqReg::SYS_CTRL2, ctrl2);
}

bool Bq769x0::setDsg(bool enable) {
  _dsgEnabled = enable;
  if (!_isHardwarePresent) return true;

  uint8_t ctrl2 = 0;
  readRegister(BqReg::SYS_CTRL2, ctrl2);
  if (enable) ctrl2 |= (1 << 1);
  else ctrl2 &= ~(1 << 1);
  return writeRegister(BqReg::SYS_CTRL2, ctrl2);
}

bool Bq769x0::isLoadPresent() const {
  if (!_isHardwarePresent) return !_simAcOnline;

  uint8_t ctrl1 = 0;
  const_cast<Bq769x0*>(this)->readRegister(BqReg::SYS_CTRL1, ctrl1);
  return (ctrl1 & (1 << 7)) != 0; // LOAD_PRESENT bit
}

bool Bq769x0::setCellBalancing(uint16_t balanceMask) {
  // Prevent adjacent cells from balancing simultaneously (Datasheet 8.3.1.3.3)
  for (int i = 0; i < 14; i++) {
    if ((balanceMask & (1 << i)) && (balanceMask & (1 << (i + 1)))) {
      balanceMask &= ~(1 << (i + 1)); // Clear adjacent cell
    }
  }

  _balancingMask = balanceMask;
  if (!_isHardwarePresent) return true;

  // Split into CELLBAL1 (cells 1-5), CELLBAL2 (6-10), CELLBAL3 (11-15)
  uint8_t cb1 = balanceMask & 0x1F;
  uint8_t cb2 = (balanceMask >> 5) & 0x1F;
  uint8_t cb3 = (balanceMask >> 10) & 0x1F;

  writeRegister(BqReg::CELLBAL1, cb1);
  if (_cellCount > 5) writeRegister(BqReg::CELLBAL2, cb2);
  if (_cellCount > 10) writeRegister(BqReg::CELLBAL3, cb3);

  return true;
}

void Bq769x0::simSetAcOnline(bool acOnline) {
  _simAcOnline = acOnline;
}

void Bq769x0::simSetCurrent(float amps) {
  _currentAmps = amps;
}

void Bq769x0::simSetBatteryLevel(float pct) {
  _simBatteryLevelPct = pct;
}

void Bq769x0::printRegisterDump() {
  Serial.println(F("\n--- [BQ769x0 Register Dump] ---"));
  for (uint8_t reg = 0; reg <= 0x33; reg++) {
    uint8_t val = 0;
    if (readRegister(reg, val)) {
      Serial.printf("  0x%02X: 0x%02X (0b" BYTE_TO_BINARY_PATTERN ")\n",
                    reg, val, BYTE_TO_BINARY(val));
    }
  }
  uint8_t g1 = 0, off = 0, g2 = 0;
  readRegister(BqReg::ADCGAIN1, g1);
  readRegister(BqReg::ADCOFFSET, off);
  readRegister(BqReg::ADCGAIN2, g2);
  Serial.printf("  0x50 (ADCGAIN1):  0x%02X\n", g1);
  Serial.printf("  0x51 (ADCOFFSET): 0x%02X\n", off);
  Serial.printf("  0x59 (ADCGAIN2):  0x%02X\n", g2);
  Serial.println(F("-------------------------------\n"));
}

bool Bq769x0::writeRegister(uint8_t reg, uint8_t value) {
  Wire.beginTransmission(_i2cAddr);
  Wire.write(reg);
  Wire.write(value);
  return (Wire.endTransmission() == 0);
}

bool Bq769x0::readRegister(uint8_t reg, uint8_t& value) {
  Wire.beginTransmission(_i2cAddr);
  Wire.write(reg);
  if (Wire.endTransmission() != 0) return false;

  if (Wire.requestFrom(_i2cAddr, (uint8_t)1) == 1) {
    value = Wire.read();
    return true;
  }
  return false;
}

bool Bq769x0::readBlock(uint8_t startReg, uint8_t* buffer, uint8_t length) {
  Wire.beginTransmission(_i2cAddr);
  Wire.write(startReg);
  if (Wire.endTransmission() != 0) return false;

  uint8_t bytesReceived = Wire.requestFrom(_i2cAddr, length);
  if (bytesReceived == length) {
    for (uint8_t i = 0; i < length; i++) {
      buffer[i] = Wire.read();
    }
    return true;
  }
  return false;
}
