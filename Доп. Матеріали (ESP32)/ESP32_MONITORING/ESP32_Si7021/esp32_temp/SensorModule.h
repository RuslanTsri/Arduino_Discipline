#pragma once
#include <Wire.h>
#include "Adafruit_Si7021.h"
#include "Config.h" // Додаємо, щоб контролер бачив I2C_SDA та I2C_SCL

class SensorModule {
private:
    Adafruit_Si7021 si7021 = Adafruit_Si7021();
    bool isConnected = false;
    unsigned long lastErrorTime = 0; // Таймер для відстеження обриву
    unsigned long lastReadTime = 0;

public:
    float currentTemp = 0.0;
    float currentHum = 0.0;

    void begin() {
        Wire.begin(I2C_SDA, I2C_SCL);
        
        // --- ЛІКИ ДЛЯ ДОВГИХ ДРОТІВ НА ЛІНІЇ ---
        // Знижуємо швидкість шини I2C, щоб сигнал не спотворювався від наведень моторів
        Wire.setClock(50000); 

        Serial.println("[СЕНСОР] Ініціалізація Si7021...");

        if (!si7021.begin()) {
            Serial.println("[ERR] Датчик не знайдено!");
            isConnected = false;
            currentTemp = -99.0;
            currentHum = -99.0;
            LedInd.errSensorBoot = true; // <--- ПОМИЛКА СТАРТУ
        } else {
            Serial.println("[OK] Знайдено датчик");
            isConnected = true;
            LedInd.errSensorBoot = false;
        }
    }

    void read() {
        if (!isConnected) return;

        if (millis() - lastReadTime < 1000) return;
        lastReadTime = millis();

        float t = si7021.readTemperature();
        float h = si7021.readHumidity();

        // Захист від битих значень (NaN) або нулів
        if (!isnan(t) && !isnan(h) && t != 0.0) {
            currentTemp = t;
            currentHum = h;
            lastErrorTime = 0;
            LedInd.errSensorRead = false;
        } else {
            LedInd.errSensorRead = true;

            if (lastErrorTime == 0) {
                lastErrorTime = millis();
            }

        if (millis() - lastErrorTime > 5000) {
            currentTemp = -99.0;
            currentHum = -99.0;
            Serial.println("[СЕНСОР АВАРІЯ] Спроба перезапуску шини I2C...");

            Wire.end();
            delay(10);
            Wire.begin(I2C_SDA, I2C_SCL);
            si7021.begin();

            lastErrorTime = millis();
          }
        }
    }
};
extern SensorModule Sensor;