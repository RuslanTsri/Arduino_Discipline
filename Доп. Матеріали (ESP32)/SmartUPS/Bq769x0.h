#ifndef BQ769X0_H
#define BQ769X0_H

#include <Arduino.h>
#include <Wire.h>

#define BYTE_TO_BINARY_PATTERN "%c%c%c%c%c%c%c%c"
#define BYTE_TO_BINARY(byte)  \
  ((byte) & 0x80 ? '1' : '0'), \
  ((byte) & 0x40 ? '1' : '0'), \
  ((byte) & 0x20 ? '1' : '0'), \
  ((byte) & 0x10 ? '1' : '0'), \
  ((byte) & 0x08 ? '1' : '0'), \
  ((byte) & 0x04 ? '1' : '0'), \
  ((byte) & 0x02 ? '1' : '0'), \
  ((byte) & 0x01 ? '1' : '0')

/**
 * ============================================================================
 * Texas Instruments BQ769x0 (BQ76920, BQ76930, BQ76940) Battery AFE Driver
 * ============================================================================
 * Supports 3S to 15S Li-Ion / LiFePO4 battery monitoring, protection and balancing.
 * Includes automated fallback to hardware simulation when physical chip is absent.
 */

namespace BqReg {
  constexpr uint8_t SYS_STAT      = 0x00;
  constexpr uint8_t CELLBAL1      = 0x01;
  constexpr uint8_t CELLBAL2      = 0x02;
  constexpr uint8_t CELLBAL3      = 0x03;
  constexpr uint8_t SYS_CTRL1     = 0x04;
  constexpr uint8_t SYS_CTRL2     = 0x05;
  constexpr uint8_t PROTECT1      = 0x06;
  constexpr uint8_t PROTECT2      = 0x07;
  constexpr uint8_t PROTECT3      = 0x08;
  constexpr uint8_t OV_TRIP       = 0x09;
  constexpr uint8_t UV_TRIP       = 0x0A;
  constexpr uint8_t CC_CFG        = 0x0B;

  constexpr uint8_t VC1_HI        = 0x0C;
  constexpr uint8_t VC1_LO        = 0x0D;
  constexpr uint8_t VC2_HI        = 0x0E;
  constexpr uint8_t VC2_LO        = 0x0F;
  constexpr uint8_t VC3_HI        = 0x10;
  constexpr uint8_t VC3_LO        = 0x11;
  constexpr uint8_t VC4_HI        = 0x12;
  constexpr uint8_t VC4_LO        = 0x13;
  constexpr uint8_t VC5_HI        = 0x14;
  constexpr uint8_t VC5_LO        = 0x15;

  constexpr uint8_t VC6_HI        = 0x16; // BQ76930 / BQ76940
  constexpr uint8_t VC6_LO        = 0x17;
  constexpr uint8_t VC7_HI        = 0x18;
  constexpr uint8_t VC7_LO        = 0x19;
  constexpr uint8_t VC8_HI        = 0x1A;
  constexpr uint8_t VC8_LO        = 0x1B;
  constexpr uint8_t VC9_HI        = 0x1C;
  constexpr uint8_t VC9_LO        = 0x1D;
  constexpr uint8_t VC10_HI       = 0x1E;
  constexpr uint8_t VC10_LO       = 0x1F;

  constexpr uint8_t VC11_HI       = 0x20; // BQ76940
  constexpr uint8_t VC11_LO       = 0x21;
  constexpr uint8_t VC12_HI       = 0x22;
  constexpr uint8_t VC12_LO       = 0x23;
  constexpr uint8_t VC13_HI       = 0x24;
  constexpr uint8_t VC13_LO       = 0x25;
  constexpr uint8_t VC14_HI       = 0x26;
  constexpr uint8_t VC14_LO       = 0x27;
  constexpr uint8_t VC15_HI       = 0x28;
  constexpr uint8_t VC15_LO       = 0x29;

  constexpr uint8_t BAT_HI        = 0x2A;
  constexpr uint8_t BAT_LO        = 0x2B;

  constexpr uint8_t TS1_HI        = 0x2C;
  constexpr uint8_t TS1_LO        = 0x2D;
  constexpr uint8_t TS2_HI        = 0x2E;
  constexpr uint8_t TS2_LO        = 0x2F;
  constexpr uint8_t TS3_HI        = 0x30;
  constexpr uint8_t TS3_LO        = 0x31;

  constexpr uint8_t CC_HI         = 0x32;
  constexpr uint8_t CC_LO         = 0x33;

  constexpr uint8_t ADCGAIN1      = 0x50;
  constexpr uint8_t ADCOFFSET     = 0x51;
  constexpr uint8_t ADCGAIN2      = 0x59;
}

namespace BqStatBits {
  constexpr uint8_t CC_READY      = (1 << 7);
  constexpr uint8_t DEVICE_XREADY = (1 << 5);
  constexpr uint8_t OVRD_ALERT    = (1 << 4);
  constexpr uint8_t UV            = (1 << 3);
  constexpr uint8_t OV            = (1 << 2);
  constexpr uint8_t SCD           = (1 << 1);
  constexpr uint8_t OCD           = (1 << 0);
}

enum class BqChipType {
  BQ76920_3S_5S,
  BQ76930_6S_10S,
  BQ76940_9S_15S,
  SIMULATED
};

struct BqProtections {
  bool overvoltage;
  bool undervoltage;
  bool overcurrentDischarge;
  bool shortCircuitDischarge;
  bool deviceFault;
  bool alertOverride;
};

class Bq769x0 {
public:
  Bq769x0();

  /**
   * Initializes I2C bus and probes the AFE device.
   * If not found on hardware, automatically activates simulation mode.
   */
  bool begin(uint8_t primaryI2cAddr = 0x08,
             int sdaPin = 21,
             int sclPin = 22,
             int alertPin = 19,
             int bootPin = 5,
             uint8_t cellCount = 4,
             float shuntResistanceOhms = 0.005f);

  // Hardware control
  bool wakeUp();
  bool enterShipMode();

  // Read measurements (atomic 250ms interval)
  bool updateMeasurements();

  // Getters
  float getCellVoltage(uint8_t cellIndex) const; // Index 0-based
  float getPackVoltage() const;                 // Volts
  float getCurrent() const;                     // Amps (positive: charge, negative: discharge)
  float getTemperature(uint8_t sensorIndex = 0) const; // Celsius (0: TS1 / Die, 1: TS2, 2: TS3)
  float getDieTemperature() const;
  uint8_t getCellCount() const { return _cellCount; }
  BqChipType getChipType() const { return _chipType; }
  bool isHardwarePresent() const { return _isHardwarePresent; }

  // Faults & Status
  uint8_t getSystemStatus() const { return _sysStat; }
  BqProtections getActiveProtections() const;
  bool clearFaults(uint8_t faultMask = 0xFF);

  // Power FET Control
  bool setChg(bool enable);
  bool setDsg(bool enable);
  bool isChgEnabled() const { return _chgEnabled; }
  bool isDsgEnabled() const { return _dsgEnabled; }
  bool isLoadPresent() const;

  // Cell Balancing
  bool setCellBalancing(uint16_t balanceMask);
  uint16_t getBalancingStatus() const { return _balancingMask; }

  // Protection Configuration
  bool configureProtections(uint16_t ovMv, uint16_t uvMv, float ocdAmps, float scdAmps);

  // Debug register dump
  void printRegisterDump();

  // Manual simulation adjustments (active when _isHardwarePresent == false)
  void simSetAcOnline(bool acOnline);
  void simSetCurrent(float amps);
  void simSetBatteryLevel(float pct);

private:
  uint8_t _i2cAddr;
  int _sdaPin;
  int _sclPin;
  int _alertPin;
  int _bootPin;
  uint8_t _cellCount;
  float _shuntOhms;

  BqChipType _chipType;
  bool _isHardwarePresent;
  bool _chgEnabled;
  bool _dsgEnabled;

  // Calibration data from EEPROM
  uint16_t _adcGain_uV; // 365 - 396 uV/LSB
  int8_t _adcOffset_mV; // -128 to +127 mV

  // Measurement cache
  float _cellVoltages[15];
  float _packVoltage;
  float _currentAmps;
  float _temperatures[3];
  float _dieTemp;
  uint8_t _sysStat;
  uint16_t _balancingMask;

  // Simulation variables
  bool _simAcOnline;
  float _simBatteryLevelPct;

  // Low level I2C helpers
  bool writeRegister(uint8_t reg, uint8_t value);
  bool readRegister(uint8_t reg, uint8_t& value);
  bool readBlock(uint8_t startReg, uint8_t* buffer, uint8_t length);

  bool probeI2cAddress(uint8_t addr);
  void readCalibration();
  void initAfeRegisters();
  void updateSimulation();
};

#endif // BQ769X0_H
