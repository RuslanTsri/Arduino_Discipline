#pragma once
#include <Arduino.h>
#include <math.h>
#include "Config.h" 

class SensorModule {
public:
    float currentTemp = 0.0;
    float currentHum = 0.0; 

    void begin() {
        pinMode(NTC_PIN, INPUT);
        Serial.println("[СЕНСОР] Ініціалізація аналогового NTC...");
    }

    void read() {
        int adcValue = analogRead(NTC_PIN);
        
        // ВИВОДИМО СИРІ ДАНІ В КОНСОЛЬ
        Serial.printf("[DEBUG NTC] Сирий сигнал АЦП: %d\n", adcValue);
        
        if (adcValue == 0 || adcValue >= 4095) {
            Serial.println("[СЕНСОР] Помилка: обрив або КЗ датчика NTC!");
            return;
        }

        float resistance = SERIES_RESISTOR / ((4095.0 / adcValue) - 1.0);
        float steinhart = resistance / NOMINAL_RESISTANCE;
        steinhart = log(steinhart);
        steinhart /= B_COEFFICIENT;
        steinhart += 1.0 / (NOMINAL_TEMPERATURE + 273.15);
        steinhart = 1.0 / steinhart;
        steinhart -= 273.15;

        if (!isnan(steinhart) && steinhart > -50.0 && steinhart < 250.0) {
            currentTemp = steinhart;
            currentHum = 0.0; 
        }
    }
};

extern SensorModule Sensor;