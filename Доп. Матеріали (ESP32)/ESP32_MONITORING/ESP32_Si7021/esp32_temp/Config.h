#pragma once

#define DEFAULT_DEVICE_ID "SHAFA_1"
#define SERVER_URL "http://192.168.137.1:8080/api/telemetry"
#define HA_WEBHOOK_URL "http://192.168.137.1:8123/api/webhook/shafa_1_telemetry"

#define TELEMETRY_INTERVAL 1000      // Відправка даних раз на секунду
#define WIFI_RETRY_INTERVAL 15000    // Повтор при відвалі Wi-Fi (15 сек)

// Піни I2C для HTU21D (за замовчуванням на ESP32 це 21 SDA, 22 SCL)
#define I2C_SDA 21
#define I2C_SCL 22