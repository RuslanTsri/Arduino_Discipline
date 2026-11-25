#ifndef TELEGRAM_LOGIC_H
#define TELEGRAM_LOGIC_H

#include <WiFiClientSecure.h>
#include <UniversalTelegramBot.h>
#include "config.h"
#include "esp_camera.h"

WiFiClientSecure secured_client;
UniversalTelegramBot bot(BOT_TOKEN, secured_client);

void initTelegram() {
  secured_client.setCACert(TELEGRAM_CERTIFICATE_ROOT);
  secured_client.setInsecure(); // Ігноруємо перевірку сертифіката для стабільності з'єднання на ESP32
}

void sendReport(String textMessage) {
  camera_fb_t * fb = esp_camera_fb_get();  
  
  // Якщо камера не змогла зробити кадр, просто відправляємо текстове повідомлення
  if(!fb) {
    Serial.println("Camera capture failed, sending text only...");
    bot.sendMessage(CHAT_ID, textMessage, "");
    return;
  }
  
  Serial.println("Sending photo to Telegram...");

  // Формуємо ручний HTTP POST запит
  String boundary = "----ESP32CAMBoundary";
  String bodyBegin = "--" + boundary + "\r\n";
  bodyBegin += "Content-Disposition: form-data; name=\"chat_id\"\r\n\r\n";
  bodyBegin += CHAT_ID + "\r\n";

  // Якщо є текст, додаємо його як підпис (caption) до фото
  if (textMessage != "") {
    bodyBegin += "--" + boundary + "\r\n";
    bodyBegin += "Content-Disposition: form-data; name=\"caption\"\r\n\r\n";
    bodyBegin += textMessage + "\r\n";
  }

  bodyBegin += "--" + boundary + "\r\n";
  bodyBegin += "Content-Disposition: form-data; name=\"photo\"; filename=\"image.jpg\"\r\n";
  bodyBegin += "Content-Type: image/jpeg\r\n\r\n";

  String bodyEnd = "\r\n--" + boundary + "--\r\n";

  // Рахуємо загальний розмір пакета
  size_t payloadLength = bodyBegin.length() + fb->len + bodyEnd.length();

  // Підключаємось до сервера Telegram
  if (secured_client.connect("api.telegram.org", 443)) {
    secured_client.println("POST /bot" + String(BOT_TOKEN) + "/sendPhoto HTTP/1.1");
    secured_client.println("Host: api.telegram.org");
    secured_client.println("Connection: close");
    secured_client.println("Content-Type: multipart/form-data; boundary=" + boundary);
    secured_client.print("Content-Length: ");
    secured_client.println(payloadLength);
    secured_client.println(); // Порожній рядок обов'язковий перед тілом запиту

    // 1. Відправляємо заголовок
    secured_client.print(bodyBegin);

    // 2. Відправляємо саме фото шматками по 1024 байти
    uint8_t *fbBuf = fb->buf;
    size_t fbLen = fb->len;
    for (size_t n = 0; n < fbLen; n = n + 1024) {
      if (n + 1024 < fbLen) {
        secured_client.write(fbBuf, 1024);
        fbBuf += 1024;
      } else if (fbLen % 1024 > 0) {
        size_t remainder = fbLen % 1024;
        secured_client.write(fbBuf, remainder);
      }
    }

    // 3. Відправляємо кінець запиту
    secured_client.print(bodyEnd);

    // Чекаємо відповідь від сервера, щоб переконатись, що все доставлено
    while (secured_client.connected() && !secured_client.available()) {
        delay(10);
    }
    while (secured_client.available()) {
        secured_client.read(); // Очищаємо буфер відповіді
    }
    secured_client.stop();

    Serial.println("Photo sent successfully!");
  } else {
    Serial.println("Error connecting to Telegram API.");
  }

  // Обов'язково повертаємо буфер камери, щоб звільнити пам'ять!
  esp_camera_fb_return(fb); 
}

#endif