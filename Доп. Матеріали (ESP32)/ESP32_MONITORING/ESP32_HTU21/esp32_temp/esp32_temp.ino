#include "Config.h"
#include "StorageModule.h"
#include "SensorModule.h"
#include "WifiModule.h"
#include "NetworkModule.h"
#include "TerminalModule.h"

// Ініціалізація глобальних об'єктів
StorageModule Storage;
SensorModule Sensor;
WifiModule WifiNet;
NetworkModule AppNetwork; 
TerminalModule Terminal;

// Дескриптори задач FreeRTOS
TaskHandle_t TaskCore0;
TaskHandle_t TaskCore1;

// --- ЯДРО 0 (Периферія: Датчики та Термінал) ---
void core0Task(void * pvParameters) {
    Sensor.begin();
    
    for (;;) {
        Sensor.read();
        Terminal.handle();
        // Віддаємо процесорний час іншим задачам
        vTaskDelay(100 / portTICK_PERIOD_MS); 
    }
}

// --- ЯДРО 1 (Мережа: Wi-Fi, HTTP сервер, Телеметрія) ---
void core1Task(void * pvParameters) {
    WifiNet.begin();
    AppNetwork.begin(); 

    for (;;) {
        WifiNet.handle();
        if (WifiNet.isConnected()) {
            AppNetwork.handle(); // <-- Тут AppNetwork.handle()
        }
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}

void setup() {
    Serial.begin(115200);
    delay(1000);
    Serial.println("\n\n[BOOT] Ініціалізація ESP32...");

    Storage.begin();

    // Розкидаємо задачі по ядрах
    xTaskCreatePinnedToCore(core0Task, "PeripheralTask", 4096, NULL, 1, &TaskCore0, 0);
    xTaskCreatePinnedToCore(core1Task, "NetworkTask", 8192, NULL, 1, &TaskCore1, 1);
}

void loop() {
    vTaskDelete(NULL); 
}