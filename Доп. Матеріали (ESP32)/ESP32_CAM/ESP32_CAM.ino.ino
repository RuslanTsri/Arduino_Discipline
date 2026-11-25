#include <WiFi.h>
#include <NTPClient.h>
#include <WiFiUdp.h>
#include "config.h"
#include "camera_utils.h"
#include "sd_logic.h"
#include "telegram_logic.h"
#include "web_stream.h"
#include "terminal_cmds.h"

WiFiUDP ntpUDP;
NTPClient timeClient(ntpUDP, NTP_SERVER, UTC_OFFSET_SEC);

bool isLiveStreamMode = false;

void setup() {
  Serial.begin(115200);
  Serial.println("\n--- Starting System ---");

  // 1. Ініціалізація WiFi
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  while (WiFi.status() != WL_CONNECTED) {
    delay(500); Serial.print(".");
  }
  Serial.println("\nWiFi Connected! IP: " + WiFi.localIP().toString());

  // 2. Ініціалізація Камери
  if (!initCamera()) {
    Serial.println("HALT: Camera failure");
    while (true);
  }

  // 3. Перевірка SD-карти та вибір режиму роботи
  if (initSD()) {
    Serial.println("MODE: Auto Record (SD Card present)");
    initTelegram();
    timeClient.begin();
    timeClient.update();
  } else {
    Serial.println("MODE: Live Stream (No SD Card detected)");
    isLiveStreamMode = true;
    startCameraServer();
  }
}

void loop() {
  // Термінал працює завжди, поки контролер не заснув
  processSerialCommands();

  // Якщо немає SD - крутимо безкінечний цикл для веб-сервера
  if (isLiveStreamMode) {
    delay(10); 
    return; 
  }

  // ================= ЛОГІКА РОБОТИ З SD =================
  timeClient.update();
  int h = timeClient.getHours();
  int m = timeClient.getMinutes();

  // 1. Кінець дня? Звіт і глибокий сон
  if (h == END_OF_DAY_HOUR && m < 5) {
    sendReport("Робочий день завершено. Камера переходить у сплячий режим до ранку.");
    Serial.println("Going to sleep for 16 hours...");
    esp_sleep_enable_timer_wakeup(16ULL * 60 * 60 * 1000000ULL);
    esp_deep_sleep_start();
  }

  // 2. Перевірка розкладу перерв
  bool isBreak = false;
  for (int i = 0; i < SCHEDULE_COUNT; i++) {
    int startH = SCHEDULE[i][0]; int startM = SCHEDULE[i][1];
    int endH = SCHEDULE[i][2];   int endM = SCHEDULE[i][3];
    
    int currentMins = h * 60 + m;
    int startMins = startH * 60 + startM;
    int endMins = endH * 60 + endM;

    if (currentMins >= startMins && currentMins < endMins) {
      isBreak = true;
      break;
    }
  }

  // 3. Запис відео або сон
  if (isBreak) {
    String filename = "/break_" + String(h) + "_" + String(m) + ".mjpeg";
    recordMJPEG(filename, RECORD_CHUNK_SEC);
  } else {
    // Якщо зараз урок, спимо 5 хвилин для економії, потім прокидаємось і знову перевіряємо час
    Serial.println("Lesson in progress. Sleeping for 5 minutes...");
    esp_sleep_enable_timer_wakeup(5ULL * 60 * 1000000ULL);
    esp_deep_sleep_start();
  }
}