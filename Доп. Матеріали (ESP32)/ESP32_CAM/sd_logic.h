#ifndef SD_LOGIC_H
#define SD_LOGIC_H

#include "FS.h"
#include "SD_MMC.h"

bool initSD() {
  if (!SD_MMC.begin("/sdcard", true)) { // 1-bit mode
    Serial.println("SD Card Mount Failed");
    return false;
  }
  if (SD_MMC.cardType() == CARD_NONE) {
    Serial.println("No SD Card attached");
    return false;
  }
  Serial.printf("SD Card Size: %llu MB\n", SD_MMC.cardSize() / (1024 * 1024));
  return true;
}

// Функція для запису серії JPEG як MJPEG (спрощений AVI)
void recordMJPEG(String filename, int durationSec) {
  Serial.printf("Recording to %s for %d seconds...\n", filename.c_str(), durationSec);
  File file = SD_MMC.open(filename, FILE_WRITE);
  if (!file) {
    Serial.println("Failed to open file for writing");
    return;
  }

  unsigned long start = millis();
  while (millis() - start < (durationSec * 1000)) {
    camera_fb_t * fb = esp_camera_fb_get();
    if (!fb) { continue; }
    file.write(fb->buf, fb->len);
    esp_camera_fb_return(fb);
  }
  file.close();
  Serial.println("Recording finished.");
}
#endif