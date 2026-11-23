// faults.h - fault numbers. The red LED flashes this many times.
// Kept in one place so the LED codes, the Serial log and (later) the phone
// messages all agree on what each number means.

#pragma once
#include <Arduino.h>

constexpr uint8_t FAULT_TEMP_SENSOR = 1;   // SHT41 missing or giving bad data (lesson 2)
constexpr uint8_t FAULT_FAN_STALL   = 2;   // fan not spinning (lesson 5)
constexpr uint8_t FAULT_OVER_TEMP   = 3;   // box air above MAX_AIR_C (lesson 6)

// What each fault means and what the box does about it: for the phone
// messages (alerts.cpp) and the dashboard, so both say the same thing.
inline const char* faultDescription(uint8_t code) {
  switch (code) {
    case FAULT_TEMP_SENSOR: return "the temperature/humidity sensor isn't answering. Heater off, fan on a steady breeze";
    case FAULT_FAN_STALL:   return "the fan isn't spinning. Heater off; the box keeps trying to restart the fan";
    case FAULT_OVER_TEMP:   return "the air reached 35 °C. Heater off until it cools below 33 °C";
    default:                return "unknown fault";
  }
}
