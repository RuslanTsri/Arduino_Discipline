#ifndef CONFIG_H
#define CONFIG_H

// ================= НАЛАШТУВАННЯ МЕРЕЖІ =================
const char* WIFI_SSID = "Roman";
const char* WIFI_PASS = "xuod3326";

// ================= НАЛАШТУВАННЯ ТЕЛЕГРАМ =================
const char* BOT_TOKEN = "YOUR_BOT_TOKEN";
const String CHAT_ID = "YOUR_CHAT_ID";

// ================= НАЛАШТУВАННЯ ЧАСУ (NTP) ===============
const long UTC_OFFSET_SEC = 10800; // UTC+3 (Літній час України)
const char* NTP_SERVER = "pool.ntp.org";

// ================= РОЗКЛАД ПЕРЕРВ ========================
// Формат: година_початку, хвилина_початку, година_кінця, хвилина_кінця
const int SCHEDULE[][4] = {
  {9, 15, 9, 25},   // Перерва 1
  {10, 10, 10, 30}, // Перерва 2
  {11, 15, 11, 35}, // Перерва 3
  {12, 20, 12, 40}  // Перерва 4
};
const int SCHEDULE_COUNT = 4;
const int END_OF_DAY_HOUR = 16; // О 16:00 відправляємо звіт і спимо до ранку

// ================= КАМЕРА ТА ФАЙЛИ =======================
const int RECORD_CHUNK_SEC = 60; // Довжина одного відеофайлу (секунд)
// Роздільна здатність: FRAMESIZE_VGA (640x480) або FRAMESIZE_SVGA (800x600)
#define CAMERA_RESOLUTION FRAMESIZE_SVGA 

// ================= ПІНИ ESP32-CAM ========================
#define PWDN_GPIO_NUM     32
#define RESET_GPIO_NUM    -1
#define XCLK_GPIO_NUM      0
#define SIOD_GPIO_NUM     26
#define SIOC_GPIO_NUM     27
#define Y9_GPIO_NUM       35
#define Y8_GPIO_NUM       34
#define Y7_GPIO_NUM       39
#define Y6_GPIO_NUM       36
#define Y5_GPIO_NUM       21
#define Y4_GPIO_NUM       19
#define Y3_GPIO_NUM       18
#define Y2_GPIO_NUM        5
#define VSYNC_GPIO_NUM    25
#define HREF_GPIO_NUM     23
#define PCLK_GPIO_NUM     22

#endif