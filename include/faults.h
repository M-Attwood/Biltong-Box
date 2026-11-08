// faults.h - fault numbers. The red LED flashes this many times.
// Kept in one place so the LED codes, the Serial log and (later) the phone
// messages all agree on what each number means.

#pragma once
#include <Arduino.h>

constexpr uint8_t FAULT_TEMP_SENSOR = 1;   // SHT31 missing or giving bad data (lesson 2)
constexpr uint8_t FAULT_FAN_STALL   = 2;   // fan not spinning (lesson 5)
constexpr uint8_t FAULT_OVER_TEMP   = 3;   // box above the safety limit (lesson 6)
