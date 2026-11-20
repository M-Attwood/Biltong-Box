// warnings.h - "target out of reach" warnings. Unlike faults, they never stop
// the batch: they tell you WHY it's slower (or riskier) than planned.
//
// Several can be active at once, so they're stored as BIT FLAGS: one bit of a
// byte per warning, like the bits of a hardware status register.
//   active & WARN_RH_HIGH   -> non-zero if RH_HIGH is on
//   active |= WARN_RH_HIGH  -> switch it on      active &= ~WARN_RH_HIGH -> off

#pragma once
#include <Arduino.h>

constexpr uint8_t WARN_TEMP_LOW  = 1 << 0;   // bit 0: heater at its limit, air still too cold
constexpr uint8_t WARN_TEMP_HIGH = 1 << 1;   // bit 1: heater off, air still too warm (it can't cool)
constexpr uint8_t WARN_RH_HIGH   = 1 << 2;   // bit 2: fan at its maximum, air still too damp
constexpr uint8_t WARN_RH_LOW    = 1 << 3;   // bit 3: fan at its minimum, air still too dry
constexpr uint8_t WARN_MOULD     = 1 << 4;   // bit 4: very damp for hours
constexpr uint8_t WARN_NO_WEIGHT = 1 << 5;   // bit 5: no usable weight - the phase ends on time (Progress)
constexpr uint8_t WARN_COUNT     = 6;

// Bits 0-4 come from ClimateControl, bit 5 from Progress. main.cpp ORs them together.
constexpr uint8_t WARN_CLIMATE_COUNT = 5;

// Indexed by bit number. Short names for the log/screen (no spaces or commas: CSV).
constexpr const char* WARN_NAME[WARN_COUNT] = {
  "TEMP_LOW", "TEMP_HIGH", "RH_HIGH", "RH_LOW", "MOULD_RISK", "NO_WEIGHT"
};
constexpr const char* WARN_TEXT[WARN_COUNT] = {
  "heater at its limit, air still over 1 C below the aim (cold room?)",
  "heater off, air still over 1.5 C above the aim (warm room - the box can't cool)",
  "fan at its maximum, humidity still above the band (damp room air?)",
  "fan at its minimum, humidity still below the band (dry room air: case-hardening risk)",
  "humidity over 80 % for 2 h (mould risk - check the meat)",
  "no usable weight (scale missing, not calibrated, or no start weight) - finishing on TIME",
};
