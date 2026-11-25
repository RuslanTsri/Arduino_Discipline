#pragma once
#include <Arduino.h>
#include "StorageModule.h"
#include "SensorModule.h"
#include "WifiModule.h"
#include <esp_wifi.h> 

class TerminalModule {
public:
    void handle() {
        if (Serial.available()) {
            String cmd = Serial.readStringUntil('\n');
            cmd.trim();

            if (cmd == "status") {
                Serial.println("=== СТАТУС СИСТЕМИ ===");
                Serial.printf("ID: %s\n", Storage.deviceName.c_str());
                Serial.printf("IP: %s\n", WifiNet.getIP().c_str());
                Serial.printf("Датчик: %.1f C, %.1f %%\n", Sensor.currentTemp, Sensor.currentHum);
            }
            else if (cmd == "config") {
                Serial.println("=== ЛІМІТИ ===");
                Serial.printf("Temp: %.1f - %.1f C\n", Storage.minTemp, Storage.maxTemp);
                Serial.printf("Hum: %.1f - %.1f %%\n", Storage.minHum, Storage.maxHum);
            }
            else if (cmd == "power") {
                // --- НОВА КОМАНДА ДЛЯ ДІАГНОСТИКИ ЖИВЛЕННЯ ---
                Serial.println("=== ЕНЕРГЕТИЧНИЙ СТАН ===");
                Serial.printf("Частота CPU: %d MHz\n", ESP.getCpuFreqMHz());

                int8_t txPower;
                esp_wifi_get_max_tx_power(&txPower);
                // ESP32 зберігає потужність у форматі (dBm * 4), тому ділимо на 4.0
                Serial.printf("Потужність антени Wi-Fi: %.2f dBm\n", txPower / 4.0);
            }
            else {
                Serial.println("[TERM] Невідома команда. Доступні: status, config, power");
            }
        }
    }
};

extern TerminalModule Terminal;