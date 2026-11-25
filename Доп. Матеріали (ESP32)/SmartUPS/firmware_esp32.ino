/**
 * ============================================================================
 * SmartUPS ESP32 Firmware Entry Point (Dual-Core FreeRTOS with TI BQ769x0)
 * ============================================================================
 * 
 * Hardware: ESP32 Dev Module (Dual-Core Xtensa LX6 @ 240MHz)
 * BMS AFE:  Texas Instruments BQ76920 (3-5S) / BQ76930 (6-10S) / BQ76940 (9-15S)
 * IDE:      Arduino IDE / PlatformIO
 *
 * Dual-Core Task Allocation:
 *  - Core 0 (PRO_CPU): CommTask (WiFi, BLE First-Connect, MQTT PubSubClient, LEDs, NVS)
 *  - Core 1 (APP_CPU): BmsTask (Real-Time BQ769x0 I2C sampling, Hardware Protections, Balancing)
 *
 * Thread-Safety:
 *  - Inter-core Event Queue (FreeRTOS xQueue) for instantaneous alert dispatch
 *  - Mutex-protected telemetry snapshots (xSemaphore)
 * ============================================================================
 */

#include <Arduino.h>
#include "SmartUpsApp.h"
#include "SerialCommander.h"

// Головний екземпляр додатку SmartUPS
static SmartUpsApp app;

// Окремий клас-обробник команд Serial Monitor
static SerialCommander commander;

void setup() {
  // 1. Старт систем SmartUPS та запуск задач FreeRTOS на Core 0 та Core 1
  app.setup();

  // 2. Ініціалізація класу обробки серіал команд
  commander.init(
    &app.getBms(),
    &app.getWifi(),
    &app.getMqtt(),
    &app.getBle(),
    &app.getStorage(),
    [&]() {
      app.publishTelemetryNow();
    });

  // 3. Вивід меню доступних тестових команд у Serial Monitor
  commander.printHelp();
}

void loop() {
  // Обробка життєвого циклу головного додатку
  app.loop();

  // Виклик інтерактивного обробника команд Serial Monitor
  commander.handleLoop();
}
