#pragma once

#define DEFAULT_DEVICE_ID "COLD_BATH"
#define SERVER_URL "http://192.168.137.1:8080/api/telemetry"

#define TELEMETRY_INTERVAL 1000      // Відправка даних раз на секунду
#define WIFI_RETRY_INTERVAL 15000    // Повтор при відвалі Wi-Fi (15 сек)

// Піни I2C для HTU21D (за замовчуванням на ESP32 це 21 SDA, 22 SCL)
#define I2C_SDA 21
#define I2C_SCL 22


// Config NTC
// --- НАЛАШТУВАННЯ АНАЛОГОВОГО ДАТЧИКА (NTC 3362) ---
#define NTC_PIN 34             // Аналоговий пін ESP32
#define SERIES_RESISTOR 10000.0    // Опір другого резистора в дільнику (10 кОм)
#define NOMINAL_RESISTANCE 10000.0 // Опір термістора при 25°C (10 кОм)
#define NOMINAL_TEMPERATURE 25.0   // Номінальна температура (завжди 25!)
#define B_COEFFICIENT 3362.0


