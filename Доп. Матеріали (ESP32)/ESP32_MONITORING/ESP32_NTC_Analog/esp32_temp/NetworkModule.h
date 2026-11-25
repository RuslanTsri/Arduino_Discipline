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
        
        
        http.begin(wifiClient, SERVER_URL); 
        http.addHeader("Content-Type", "application/json");

        StaticJsonDocument<256> doc;
        doc["EXE_ID"] = Storage.deviceName;
        doc["ip"] = WifiNet.getIP();
        
        JsonObject data = doc.createNestedObject("data");
        data["temp"] = String(Sensor.currentTemp, 1);
        data["hum"] = String(Sensor.currentHum, 1);

        String payload;
        serializeJson(doc, payload);

        int httpResponseCode = http.POST(payload);

        if (httpResponseCode > 0) {
            if(httpResponseCode != 200) {
                 Serial.printf("[HTTP] Відповідь: %d\n", httpResponseCode);
            }
        } else {
            Serial.printf("[HTTP ERR] Код помилки: %d\n", httpResponseCode);
        }
        http.end();
    }
};

// ЗВЕРНИ УВАГУ СЮДИ: Тепер це AppNetwork
extern NetworkModule AppNetwork;