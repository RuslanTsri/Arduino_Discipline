#pragma once
#include <Arduino.h>

#define LED_PIN 2 

enum SystemState {
    STATE_OK = 0,
    STATE_EMERGENCY_STOP,   // 1. Аварійна кнопка!
    STATE_BOOT_ERR,         // 2. Датчик не знайдено при старті
    STATE_WIFI_DISCONNECTED,// 3. Відпав Wi-Fi
    STATE_SERVER_ERR,       // 4. Node.js сервер не відповідає
    STATE_READ_ERR          // 5. Перешкоди / NaN
};

class LedIndicatorModule {
private:
    SystemState currentState = STATE_OK;
    unsigned long stepTimer = 0;
    int currentStep = 0;

public:
    // Прапорці помилок (їх будуть вмикати/вимикати інші модулі)
    bool errEmergency = false;
    bool errSensorBoot = false;
    bool errWifi = false;
    bool errServer = false;
    bool errSensorRead = false;

    void begin() {
        pinMode(LED_PIN, OUTPUT);
        digitalWrite(LED_PIN, LOW);
    }

    void handle() {
        // --- СИСТЕМА ПРІОРИТЕТІВ ---
        SystemState targetState = STATE_OK;
        
        if (errEmergency)        targetState = STATE_EMERGENCY_STOP;
        else if (errSensorBoot)  targetState = STATE_BOOT_ERR;
        else if (errWifi)        targetState = STATE_WIFI_DISCONNECTED;
        else if (errServer)      targetState = STATE_SERVER_ERR;
        else if (errSensorRead)  targetState = STATE_READ_ERR;

        // Якщо стан змінився (наприклад, з'явилась нова помилка)
        if (currentState != targetState) {
            currentState = targetState;
            currentStep = 0;
            stepTimer = millis();
            digitalWrite(LED_PIN, LOW);
        }

        unsigned long now = millis();

        // --- МАЛЮНКИ МИГОТІННЯ ---
        switch (currentState) {
            case STATE_OK:
                digitalWrite(LED_PIN, LOW);
                break;

            case STATE_EMERGENCY_STOP: // --- СТРОБОСКОП (Безперервно швидко) ---
                if (now - stepTimer > 100) {
                    stepTimer = now;
                    digitalWrite(LED_PIN, !digitalRead(LED_PIN));
                }
                break;

            case STATE_BOOT_ERR: // --- 3 коротких + пауза 2с ---
                {
                    const int durations[] = {200, 200, 200, 200, 200, 200, 2000};
                    const bool states[]    = {HIGH, LOW, HIGH, LOW, HIGH, LOW, LOW};
                    if (now - stepTimer > durations[currentStep]) {
                        stepTimer = now;
                        digitalWrite(LED_PIN, states[currentStep]);
                        currentStep = (currentStep + 1) % 7;
                    }
                }
                break;

            case STATE_WIFI_DISCONNECTED: // --- 2 коротких + пауза 2с ---
                {
                    const int durations[] = {200, 200, 200, 200, 2000};
                    const bool states[]    = {HIGH, LOW, HIGH, LOW, LOW};
                    if (now - stepTimer > durations[currentStep]) {
                        stepTimer = now;
                        digitalWrite(LED_PIN, states[currentStep]);
                        currentStep = (currentStep + 1) % 5;
                    }
                }
                break;

            case STATE_SERVER_ERR: // --- 4 коротких + пауза 2с ---
                {
                    const int durations[] = {200, 200, 200, 200, 200, 200, 200, 200, 2000};
                    const bool states[]    = {HIGH, LOW, HIGH, LOW, HIGH, LOW, HIGH, LOW, LOW};
                    if (now - stepTimer > durations[currentStep]) {
                        stepTimer = now;
                        digitalWrite(LED_PIN, states[currentStep]);
                        currentStep = (currentStep + 1) % 9;
                    }
                }
                break;

            case STATE_READ_ERR: // --- 1 довгий, 2 коротких + пауза 2с ---
                {
                    const int durations[] = {600, 200, 200, 200, 200, 200, 2000};
                    const bool states[]    = {HIGH, LOW, HIGH, LOW, HIGH, LOW, LOW};
                    if (now - stepTimer > durations[currentStep]) {
                        stepTimer = now;
                        digitalWrite(LED_PIN, states[currentStep]);
                        currentStep = (currentStep + 1) % 7;
                    }
                }
                break;
        }
    }
};

extern LedIndicatorModule LedInd;