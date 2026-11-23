// watchdog.cpp - see watchdog.h. Uses the ESP-IDF "task watchdog".

#include "watchdog.h"
#include <esp_task_wdt.h>
#include <esp_system.h>

namespace Watchdog {

void begin(uint32_t timeoutS) {
  // (timeout, panic): panic = true means "reboot when it fires", not just print a warning.
  esp_task_wdt_init(timeoutS, true);
  esp_task_wdt_add(nullptr);   // nullptr = "the task calling this" = the loop task
}

void feed() {
  esp_task_wdt_reset();
}

bool lastResetWasWatchdog() {
  const esp_reset_reason_t r = esp_reset_reason();
  return r == ESP_RST_TASK_WDT || r == ESP_RST_INT_WDT || r == ESP_RST_WDT;
}

const char* lastResetReason() {
  switch (esp_reset_reason()) {
    case ESP_RST_POWERON:  return "power on";
    case ESP_RST_SW:       return "software restart";
    case ESP_RST_PANIC:    return "CRASH (panic)";
    case ESP_RST_INT_WDT:  return "WATCHDOG (interrupt)";
    case ESP_RST_TASK_WDT: return "WATCHDOG (loop froze)";
    case ESP_RST_WDT:      return "WATCHDOG (other)";
    case ESP_RST_BROWNOUT: return "BROWNOUT (supply voltage dipped)";
    case ESP_RST_EXT:      return "reset pin";
    case ESP_RST_DEEPSLEEP:return "wake from deep sleep";
    default:               return "unknown";
  }
}

}  // namespace Watchdog
