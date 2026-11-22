// warnings.h - "target out of reach" and "weighing trouble" warnings. Unlike
// faults, they never stop the batch: they tell you WHY it's slower (or riskier)
// than planned, or why the box stopped trusting the scale.
//
// Several can be active at once, so they're stored as BIT FLAGS: one bit per
// warning, like the bits of a hardware status register. There are more than
// 8, so they live in a uint16_t (16 bits).
//   active & WARN_RH_HIGH   -> non-zero if RH_HIGH is on
//   active |= WARN_RH_HIGH  -> switch it on      active &= ~WARN_RH_HIGH -> off

#pragma once
#include <Arduino.h>

constexpr uint16_t WARN_TEMP_LOW    = 1 << 0;   // bit 0: heater at its limit, air still too cold
constexpr uint16_t WARN_TEMP_HIGH   = 1 << 1;   // bit 1: heater off, air still too warm (it can't cool)
constexpr uint16_t WARN_RH_HIGH     = 1 << 2;   // bit 2: fan at its maximum, air still too damp
constexpr uint16_t WARN_RH_LOW      = 1 << 3;   // bit 3: fan at its minimum, air still too dry
constexpr uint16_t WARN_MOULD       = 1 << 4;   // bit 4: very damp for hours
constexpr uint16_t WARN_NO_WEIGHT   = 1 << 5;   // bit 5: no usable weight - the phase ends on time
constexpr uint16_t WARN_WEIGHT_JUMP = 1 << 6;   // bit 6: the weight stepped suddenly and stayed there
constexpr uint16_t WARN_WEIGHT_POOR = 1 << 7;   // bit 7: weighing integrity POOR - time rules took over
constexpr uint16_t WARN_SCALE_DRIFT = 1 << 8;   // bit 8: end-of-batch check: the zero drifted too far
constexpr uint16_t WARN_SLOW_DRYING = 1 << 9;   // bit 9: weight goal not reached in 1.5 x the timed hours
constexpr uint8_t  WARN_COUNT       = 10;

// Bits 0-4 come from ClimateControl, bits 5-9 from Progress. main.cpp ORs them together.
constexpr uint8_t WARN_CLIMATE_COUNT = 5;

// Indexed by bit number. Short names for the log/screen (no spaces or commas: CSV).
constexpr const char* WARN_NAME[WARN_COUNT] = {
  "TEMP_LOW", "TEMP_HIGH", "RH_HIGH", "RH_LOW", "MOULD_RISK",
  "NO_WEIGHT", "WEIGHT_JUMP", "WEIGHT_POOR", "SCALE_DRIFT", "SLOW_DRYING",
};
constexpr const char* WARN_TEXT[WARN_COUNT] = {
  "heater at its limit, air still over 1 C below the aim (cold room?)",
  "heater off, air still over 1.5 C above the aim (warm room - the box can't cool)",
  "fan at its maximum, humidity still above the band (damp room air?)",
  "fan at its minimum, humidity still below the band (dry room air: case-hardening risk)",
  "humidity over 80 % for 2 h (mould risk - check the meat)",
  "no usable weight (scale missing, not calibrated, or no start weight) - finishing on TIME",
  "the weight stepped suddenly and stayed (a strip fell? the rack moved?) - counted against integrity",
  "weighing integrity POOR for 30 min - the timed rules have taken over until it recovers",
  "end-of-batch check: the empty rack's zero drifted more than allowed - check the scale mount",
  "the weight goal still isn't reached after 1.5 x the timed hours - check the meat and the scale",
};
