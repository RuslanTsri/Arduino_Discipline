#ifndef TERMINAL_CMDS_H
#define TERMINAL_CMDS_H

#include "telegram_logic.h"

void processSerialCommands() {
  if (Serial.available() > 0) {
    String cmd = Serial.readStringUntil('\n');
    cmd.trim();
    cmd.toUpperCase();

    if (cmd == "PING") {
      Serial.println("PONG - System is alive.");
    } 
    else if (cmd == "REPORT") {
      Serial.println("Manual trigger: Sending Telegram report...");
      sendReport("🛠 Тестовий звіт з терміналу");
    } 
    else if (cmd == "IP") {
      Serial.println("IP: " + WiFi.localIP().toString());
    }
    else {
      Serial.println("Unknown command. Available: PING, REPORT, IP");
    }
  }
}
#endif