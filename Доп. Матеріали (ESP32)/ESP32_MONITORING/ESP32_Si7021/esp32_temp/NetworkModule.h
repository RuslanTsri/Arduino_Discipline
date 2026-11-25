#pragma once
#include <HTTPClient.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include "Config.h"
#include "StorageModule.h"
#include "SensorModule.h"
#include "WifiModule.h"

class NetworkModule {
private:
    WebServer server{80};
    unsigned long lastTelemetry = 0;

public:
    void begin() {
        // Ендпоінт для Tauri, щоб змінювати налаштування (POST /config)
        server.on("/config", HTTP_POST, [this]() {
            if (server.hasArg("plain") == false) {
                server.send(400, "text/plain", "Body not received");
                return;
            }
            String body = server.arg("plain");
            StaticJsonDocument<512> doc;
            DeserializationError error = deserializeJson(doc, body);

            if (error) {
                server.send(400, "text/plain", "Invalid JSON");
                return;
            }

            // Оновлюємо дані в Storage
            Storage.updateConfig(
                doc["name"] | Storage.deviceName,
                doc["minTemp"] | Storage.minTemp,
                doc["maxTemp"] | Storage.maxTemp,
                doc["minHum"] | Storage.minHum,
                doc["maxHum"] | Storage.maxHum
            );

            server.send(200, "application/json", "{\"status\":\"success\"}");
            Serial.println("[API] Отримано нові налаштування від Tauri!");
        });

        server.begin();
    }

    void handle() {
        server.handleClient(); // Слухаємо вхідні запити від Tauri

        // Відправка телеметрії на бекенд
        if (millis() - lastTelemetry >= TELEMETRY_INTERVAL) {
            lastTelemetry = millis();
            sendTelemetry();
        }
    }

    void sendTelemetry() {
        if (!WifiNet.isConnected()) return;

        WiFiClient wifiClient; 
        HTTPClient http;
        
        // Створюємо наш JSON-пакет
        StaticJsonDocument<256> doc;
        doc["EXE_ID"] = Storage.deviceName;
        doc["ip"] = WifiNet.getIP();
        
        JsonObject data = doc.createNestedObject("data");
        data["temp"] = round(Sensor.currentTemp * 10.0) / 10.0;
        data["hum"] = round(Sensor.currentHum * 10.0) / 10.0;

        String payload;
        serializeJson(doc, payload);

        // ==========================================
        // ПОСТРІЛ 1: На твій кастомний Node.js сервер
        // ==========================================
        http.begin(wifiClient, SERVER_URL); 
        http.addHeader("Content-Type", "application/json");
        int httpResponseCode = http.POST(payload);

        if (httpResponseCode > 0) {
            if(httpResponseCode == 200) {
                LedInd.errServer = false; 
            } else {
                LedInd.errServer = true; 
            }
        } else {
            LedInd.errServer = true; 
        }
        http.end(); // Закриваємо перше з'єднання

        // ==========================================
        // ПОСТРІЛ 2: Дублюємо в Home Assistant
        // ==========================================
        http.begin(wifiClient, HA_WEBHOOK_URL); 
        http.addHeader("Content-Type", "application/json");
        
        // Використовуємо той самий згенерований payload
        int haResponseCode = http.POST(payload); 

        // Для відлагодження можеш вивести в консоль, що сказав HA
        if (haResponseCode > 0 && haResponseCode != 200) {
            Serial.printf("[HA HTTP] Відповідь Home Assistant: %d\n", haResponseCode);
        }
        http.end(); // Закриваємо друге з'єднання
    }
};

extern NetworkModule AppNetwork;