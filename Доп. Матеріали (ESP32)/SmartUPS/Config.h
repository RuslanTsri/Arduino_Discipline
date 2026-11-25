#ifndef SMARTUPS_CONFIG_H
#define SMARTUPS_CONFIG_H

#include <Arduino.h>

// =========================================================================
// Firmware Version & Identification
// =========================================================================
#define FIRMWARE_VERSION        "2.0.0-dualcore"
#define DEFAULT_DEVICE_NAME     "SmartUPS-ESP32"

// =========================================================================
// FreeRTOS Dual-Core CPU Affinity
// ESP32 has two 240MHz Xtensa LX6 cores:
//  - Core 0 (PRO_CPU): Network, WiFi, BLE, MQTT, Flash/NVS operations
//  - Core 1 (APP_CPU): Real-time BMS safety loop, I2C sampling, protection
// =========================================================================
#define CORE_COMM               0   // Communication Core (WiFi, BLE, MQTT, LEDs)
#define CORE_BMS                1   // Real-Time Safety Core (BQ769x0 AFE, Protections)

#define STACK_COMM_TASK         8192
#define STACK_BMS_TASK          8192

#define PRIORITY_COMM_TASK      1   // Standard priority for network tasks
#define PRIORITY_BMS_TASK       3   // High priority for real-time safety loop

// =========================================================================
// BQ769x0 Hardware & I2C Configuration (BQ76920 / BQ76930 / BQ76940)
// =========================================================================
#define BQ_I2C_SDA_PIN          21  // ESP32 default I2C SDA
#define BQ_I2C_SCL_PIN          22  // ESP32 default I2C SCL
#define BQ_I2C_FREQUENCY        100000 // 100 kHz standard mode for BQ769x0

#define BQ_I2C_ADDR_PRIMARY     0x08   // 7-bit I2C address for BQ769x00 / BQ769x03
#define BQ_I2C_ADDR_SECONDARY   0x18   // 7-bit I2C address for BQ769x06 / BQ769x07

#define BQ_ALERT_PIN            19  // Hardware ALERT interrupt pin from BQ769x0 (Active HIGH)
#define BQ_BOOT_TS1_PIN         5   // TS1 pulse boot pin (to wake AFE from SHIP mode)

// Battery Pack Characteristics
#define DEFAULT_CELL_COUNT      4      // Default 4S (12V LiFePO4 / Li-Ion), configurable 3-15S
#define SHUNT_RESISTOR_OHMS     0.005f // 5 mOhm current sense resistor (SRP/SRN)
#define NOMINAL_CAPACITY_AH     20.0f  // Default 20 Ah pack capacity for runtime calc

// Hardware Protection Thresholds (Loaded into AFE registers)
#define OV_PROTECT_MV           3650   // Overvoltage trip (e.g. 3.65V for LiFePO4, 4.25V for Li-ion)
#define UV_PROTECT_MV           2600   // Undervoltage trip (e.g. 2.60V for LiFePO4, 2.80V for Li-ion)
#define OCD_PROTECT_A           25.0f  // Overcurrent in discharge threshold
#define SCD_PROTECT_A           50.0f  // Short-circuit in discharge threshold

// Cell Balancing Settings
#define BALANCING_MIN_CELL_MV   3350   // Minimum cell voltage to start balancing
#define BALANCING_DIFF_MV       15     // Minimum delta between max and min cell (mV) to trigger

// =========================================================================
// INA3221 Triple-Channel Power & Bus Voltage Monitor Configuration
// Senses: CH1 = Grid/Charger In, CH2 = Battery, CH3 = Output Load (Watts)
// =========================================================================
#define INA3221_I2C_ADDR        0x40   // Default I2C address (A0 pulled to GND)
#define INA_CH1_SHUNT_OHMS      0.010f // 10 mOhm for CH1 (Grid In: up to 16.3A)
#define INA_CH2_SHUNT_OHMS      0.005f // 5 mOhm for CH2 (Battery Rail: up to 32.7A)
#define INA_CH3_SHUNT_OHMS      0.010f // 10 mOhm for CH3 (Output Load: up to 16.3A)
#define INA_GRID_ONLINE_MIN_V   10.0f  // Grid considered active when CH1 Bus Voltage > 10.0V

// =========================================================================
// Bluetooth Low Energy (BLE) UUIDs (First-Connect Provisioning)
// =========================================================================
#define BLE_SERVICE_UUID                "4fafc201-1fb5-459e-8fcc-c5c9c331914b"
#define BLE_CHAR_DEVICE_INFO_UUID       "beb5483e-36e1-4688-b7f5-ea07361b26a8" // Read: MAC, FW Version, Device Name
#define BLE_CHAR_WIFI_SCAN_UUID         "beb5483e-36e1-4688-b7f5-ea07361b26a9" // Read/Notify: Discovered WiFi Networks JSON
#define BLE_CHAR_WIFI_CRED_UUID         "beb5483e-36e1-4688-b7f5-ea07361b26aa" // Write: {"ssid":"...","pass":"...","name":"..."}
#define BLE_CHAR_STATUS_UUID            "beb5483e-36e1-4688-b7f5-ea07361b26ab" // Read/Notify: Provisioning Status & IP

// =========================================================================
// Default MQTT Broker Configuration (can be updated via BLE or Serial)
// =========================================================================
#define DEFAULT_MQTT_BROKER     "broker.emqx.io"
#define DEFAULT_MQTT_PORT       1883
#define DEFAULT_MQTT_TOPIC_ROOT "smartups"

// =========================================================================
// Timing & Intervals (Milliseconds)
// =========================================================================
#define BMS_SAMPLE_INTERVAL_MS  250      // BQ769x0 ADC & CC conversion window (250 ms)
#define TELEMETRY_INTERVAL_MS   3000     // Publish MQTT telemetry every 3 seconds
#define WIFI_RETRY_INTERVAL_MS  5000     // Retry WiFi every 5 seconds if disconnected
#define MQTT_RETRY_INTERVAL_MS  5000     // Retry MQTT connection every 5 seconds

// =========================================================================
// Hardware LEDs & Serial
// =========================================================================
#define SERIAL_BAUD_RATE        115200

#define LED_BLUE_PIN            2        // Built-in Blue LED (Core 0: WiFi / BLE / Normal OK)
#define LED_RED_PIN             4        // Red LED (Core 1: Battery mode / BMS Fault / Critical)

#endif // SMARTUPS_CONFIG_H
