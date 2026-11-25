#pragma once
#include <WiFi.h>
#include "Config.h"
#include "Secrets.h"

class WifiModule {
private:
    unsigned long lastRetry = 0;

public:
    void begin() {
        WiFi.mode(WIFI_STA);
        connect();
    }

    void connect() {
        if (WiFi.status() == WL_CONNECTED) return;
        
        Serial.printf("\n[WIFI] Підключення до %s...\n", WIFI_SSID);
        WiFi.begin(WIFI_SSID, WIFI_PASS);
        
        int attempts = 0;
        while (WiFi.status() != WL_CONNECTED && attempts < 10) {
            vTaskDelay(500 / portTICK_PERIOD_MS);
            Serial.print(".");
            attempts++;
        }

        if (WiFi.status() == WL_CONNECTED) {
            Serial.println("\n[OK] WiFi підключено!");
            Serial.print("[INFO] IP адреса: ");
            Serial.println(WiFi.localIP());
        } else {
            Serial.println("\n[ERR] Помилка підключення. Очікування 15с...");
        }
    }

    void handle() {
        if (WiFi.status() != WL_CONNECTED) {
            if (millis() - lastRetry >= WIFI_RETRY_INTERVAL) {
                lastRetry = millis();
                connect();
            }
        }
    }

    bool isConnected() { return WiFi.status() == WL_CONNECTED; }
    String getIP() { return WiFi.localIP().toString(); }
};

extern WifiModule WifiNet;