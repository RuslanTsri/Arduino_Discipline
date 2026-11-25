#include "Config.h"
#include "StorageModule.h"
#include "SensorModule.h"
#include "WifiModule.h"
#include "NetworkModule.h"
#include "TerminalModule.h"
#include "LedIndicator.h"
#include "esp32-hal-cpu.h" // <-- ДОДАНО ДЛЯ КЕРУВАННЯ ЧАСТОТОЮ ПРОЦЕСОРА

// Ініціалізація глобальних об'єктів
StorageModule Storage;
SensorModule Sensor;
WifiModule WifiNet;
NetworkModule AppNetwork;
TerminalModule Terminal;
LedIndicatorModule LedInd;

// Дескриптори задач FreeRTOS
TaskHandle_t TaskCore0;
TaskHandle_t TaskCore1;

// --- ЯДРО 0 (Периферія: Датчики, Термінал, Світлодіод) ---
void core0Task(void * pvParameters) {
    LedInd.begin();
    Sensor.begin();

    for (;;) {
        Sensor.read();
        Terminal.handle();
        LedInd.handle();

        // Віддаємо процесорний час іншим задачам
        // Зменшено до 50мс, щоб блимання було плавним і не пропускало кроки
        vTaskDelay(50 / portTICK_PERIOD_MS);
    }
}

// --- ЯДРО 1 (Мережа: Wi-Fi, HTTP сервер, Телеметрія) ---
void core1Task(void * pvParameters) {
   
    vTaskDelay(2000 / portTICK_PERIOD_MS);

    WifiNet.begin();
    AppNetwork.begin();

    for (;;) {
        WifiNet.handle();
        if (WifiNet.isConnected()) {
            AppNetwork.handle();
        }
        vTaskDelay(10 / portTICK_PERIOD_MS);
    }
}

void setup() {
    // --- ЕНЕРГООПТИМІЗАЦІЯ ---
    // Знижуємо частоту процесора з 240 МГц до 80 МГц.
    // Це суттєво зменшить базове споживання струму платою і запобігатиме просадкам напруги
    setCpuFrequencyMhz(80);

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