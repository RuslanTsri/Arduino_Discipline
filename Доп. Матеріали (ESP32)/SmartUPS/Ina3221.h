#ifndef INA3221_H
#define INA3221_H

#include <Arduino.h>
#include <Wire.h>

/**
 * ============================================================================
 * Texas Instruments INA3221 Triple-Channel Shunt & Bus Voltage Monitor Driver
 * ============================================================================
 * Senses bus voltages (0V to 26V) and shunt currents across 3 independent channels:
 *  - Channel 1: Input / Grid Power Supply (Charger / 220V adapter rail)
 *  - Channel 2: Battery Pack Rail (High-precision voltage & battery current)
 *  - Channel 3: Output Load Rail (Direct consumer load voltage & current -> True Watts)
 *
 * Supports hardware presence auto-detection (Manufacturer ID: 0x5449, Die ID: 0x3220)
 * with seamless fallback to emulation mode when hardware is not plugged in.
 */

namespace InaReg {
  constexpr uint8_t CONFIGURATION         = 0x00;
  constexpr uint8_t CH1_SHUNT_VOLTAGE     = 0x01;
  constexpr uint8_t CH1_BUS_VOLTAGE       = 0x02;
  constexpr uint8_t CH2_SHUNT_VOLTAGE     = 0x03;
  constexpr uint8_t CH2_BUS_VOLTAGE       = 0x04;
  constexpr uint8_t CH3_SHUNT_VOLTAGE     = 0x05;
  constexpr uint8_t CH3_BUS_VOLTAGE       = 0x06;

  constexpr uint8_t CH1_CRITICAL_ALERT    = 0x07;
  constexpr uint8_t CH1_WARNING_ALERT     = 0x08;
  constexpr uint8_t CH2_CRITICAL_ALERT    = 0x09;
  constexpr uint8_t CH2_WARNING_ALERT     = 0x0A;
  constexpr uint8_t CH3_CRITICAL_ALERT    = 0x0B;
  constexpr uint8_t CH3_WARNING_ALERT     = 0x0C;

  constexpr uint8_t SHUNT_VOLTAGE_SUM     = 0x0D;
  constexpr uint8_t SHUNT_VOLTAGE_SUM_LIM = 0x0E;
  constexpr uint8_t MASK_ENABLE           = 0x0F;
  constexpr uint8_t POWER_VALID_UPPER_LIM = 0x10;
  constexpr uint8_t POWER_VALID_LOWER_LIM = 0x11;

  constexpr uint8_t MANUFACTURER_ID       = 0xFE; // Returns 0x5449 ('TI')
  constexpr uint8_t DIE_ID                = 0xFF; // Returns 0x3220
}

struct InaChannelData {
  float busVoltage;   // Volts (0.0 to 26.0 V, LSB = 8 mV)
  float shuntVoltage; // Millivolts (-163.8 to +163.8 mV, LSB = 40 uV)
  float currentAmps;  // Amperes (shuntVoltage / shuntResistor)
  float powerWatts;   // Watts (busVoltage * currentAmps)
};

class Ina3221 {
public:
  Ina3221();

  /**
   * Initializes the INA3221 sensor on I2C bus.
   * Checks Manufacturer ID (0x5449) and Die ID (0x3220).
   * If not detected, automatically activates high-fidelity emulation.
   */
  bool begin(uint8_t i2cAddr = 0x40,
             float ch1ShuntOhms = 0.010f,
             float ch2ShuntOhms = 0.005f,
             float ch3ShuntOhms = 0.010f);

  // Read all 3 channels
  bool updateMeasurements();

  // Channel accessors
  const InaChannelData& getChannel(uint8_t channel) const; // channel: 1, 2, or 3
  const InaChannelData& getInputGrid() const { return _ch1; }  // CH1: Grid / Charger
  const InaChannelData& getBattery() const   { return _ch2; }  // CH2: Battery
  const InaChannelData& getLoad() const      { return _ch3; }  // CH3: Output Load

  // Overall system metrics derived from 3 channels
  bool isGridPowerValid() const;   // True if Input Voltage > 10.0V
  float getTotalLoadWatts() const; // Channel 3 power
  bool isHardwarePresent() const { return _isHardwarePresent; }

  // Manual simulation overrides
  void simSetGridActive(bool active);
  void simSetLoadWatts(float watts);

private:
  uint8_t _i2cAddr;
  float _shuntOhms[3];
  bool _isHardwarePresent;

  InaChannelData _ch1; // Input / Charger (Grid)
  InaChannelData _ch2; // Battery
  InaChannelData _ch3; // Output Load

  bool _simGridActive;
  float _simLoadWatts;

  bool writeRegister(uint8_t reg, uint16_t value);
  bool readRegister(uint8_t reg, uint16_t& value);
  void updateSimulation();
};

#endif // INA3221_H
