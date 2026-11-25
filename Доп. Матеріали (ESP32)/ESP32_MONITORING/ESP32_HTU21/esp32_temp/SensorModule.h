#pragma once
#include <Wire.h>
#include "Adafruit_HTU21DF.h"
#include "Config.h" // Додаємо, щоб бачити I2C_SDA та I2C_SCL

class SensorModule {
private:
    Adafruit_HTU21DF htu21df = Adafruit_HTU21DF();
    bool isConnected = false;
    unsigned long lastErrorTime = 0; 

public:
    float currentTemp = 0.0;
    float currentHum = 0.0;

    void begin() {
        Wire.begin(I2C_SDA, I2C_SCL);
        
        // --- ЛІКИ ДЛЯ ДОВГИХ ДРОТІВ НА ЛІНІЇ ---
        // Стандартна швидкість 50000, 
        // щоб сигнал не "змазувався" від ємності кабелю та наведень.
        Wire.setClock(50000); 

        Serial.println("[СЕНСОР] Ініціалізація HTU21DF...");

        if (!htu21df.begin()) {
            Serial.println("[ERR] Датчик HTU21DF не знайдено! Перевірте контакти (SDA=21, SCL=22).");
            isConnected = false;
        } else {
            Serial.println("[OK] Знайдено датчик: HTU21DF");
            isConnected = true;
        }
    }

    void read() {
        if (!isConnected) return;
        
        float t = htu21df.readTemperature();
        float h = htu21df.readHumidity();

        // Захист від битих значень (NaN)
        if (!isnan(t) && !isnan(h)) {
            currentTemp = t;
            currentHum = h;
            lastErrorTime = 0; // Скидаємо таймер помилок, бо дані прийшли успішно
            
        } else {
            // Якщо сталася помилка читання (відійшов дріт або перешкоди)
            if (lastErrorTime == 0) {
                lastErrorTime = millis(); // Запускаємо таймер обриву
            }

            // Якщо датчик мовчить довше 5 секунд (5000 мс)
            if (millis() - lastErrorTime > 5000) {
                // Штучно ставимо -99, щоб SCADA-панель зрозуміла, що це АВАРІЯ, а не просто стабільна температура
                currentTemp = -99.0;
                currentHum = -99.0;
                
                Serial.println("[СЕНСОР АВАРІЯ] Дані застаріли! Датчик не відповідає більше 5 секунд.");
                lastErrorTime = millis(); // Щоб не спамити без зупинки
            }
        }
    }
};

extern SensorModule Sensor;