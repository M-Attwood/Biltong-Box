// Step 0: board check.
// Blinks the onboard LED (GPIO 2) and prints what the chip reports about itself,
// so we can confirm the board, flash size and PSRAM before adding any sensors.

#include <Arduino.h>

constexpr int LED_PIN = 2;

void printBoardInfo() {
  Serial.println();
  Serial.println("=== Smart Biltong Box: board check ===");
  Serial.printf("Chip:       %s rev %d, %d cores @ %d MHz\n",
                ESP.getChipModel(), ESP.getChipRevision(),
                ESP.getChipCores(), ESP.getCpuFreqMHz());
  Serial.printf("Flash:      %u MB\n", ESP.getFlashChipSize() / (1024 * 1024));
  Serial.printf("PSRAM:      %u KB\n", ESP.getPsramSize() / 1024);
  Serial.printf("Free heap:  %u KB\n", ESP.getFreeHeap() / 1024);
  Serial.printf("MAC:        %012llX\n", ESP.getEfuseMac());
}

void setup() {
  Serial.begin(115200);
  delay(1500);  // give the serial monitor time to connect
  pinMode(LED_PIN, OUTPUT);
  printBoardInfo();
}

void loop() {
  static uint32_t last = 0;
  static bool on = false;
  if (millis() - last >= 500) {
    last = millis();
    on = !on;
    digitalWrite(LED_PIN, on);
  }
  static uint32_t lastInfo = 0;
  if (millis() - lastInfo >= 10000) {  // repeat every 10 s in case the monitor opened late
    lastInfo = millis();
    printBoardInfo();
  }
}
