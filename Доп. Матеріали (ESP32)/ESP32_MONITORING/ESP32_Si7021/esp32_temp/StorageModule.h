#pragma once
#include <Preferences.h>

class StorageModule {
private:
    Preferences preferences;

public:
    String deviceName;
    float minTemp, maxTemp, minHum, maxHum;

    void begin() {
        preferences.begin("config", false);
        // Завантажуємо або ставимо дефолтні значення
        deviceName = preferences.getString("name", DEFAULT_DEVICE_ID);
        minTemp = preferences.getFloat("minT", 10.0);
        maxTemp = preferences.getFloat("maxT", 100.0);
        minHum = preferences.getFloat("minH", 10.0);
        maxHum = preferences.getFloat("maxH", 80.0);
    }

    void updateConfig(String name, float mint, float maxt, float minh, float maxh) {
        deviceName = name; minTemp = mint; maxTemp = maxt; minHum = minh; maxHum = maxh;
        preferences.putString("name", name);
        preferences.putFloat("minT", mint);
        preferences.putFloat("maxT", maxt);
        preferences.putFloat("minH", minh);
        preferences.putFloat("maxH", maxh);
    }
};

extern StorageModule Storage; // Глобальний екземпляр