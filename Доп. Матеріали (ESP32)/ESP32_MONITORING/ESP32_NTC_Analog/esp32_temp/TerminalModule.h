#pragma once
#include <Arduino.h>
#include "StorageModule.h"
#include "SensorModule.h"
#include "WifiModule.h"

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
            else {
                Serial.println("[TERM] Невідома команда. Доступні: status, config");
            }
        }
    }
};

extern TerminalModule Terminal;