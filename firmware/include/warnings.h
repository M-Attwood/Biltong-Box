// warnings.h - "target out of reach" and "weighing trouble" warnings. Unlike
// faults, they never stop the batch: they tell you WHY it's slower (or riskier)
// than planned, or why the box stopped trusting the scale.
//
// Several can be active at once, so they're stored as BIT FLAGS: one bit per
// warning, like the bits of a hardware status register. There are more than
// 8, so they live in a uint16_t (16 bits).
//   active & WARN_RH_LOW   -> non-zero if RH_LOW is on
//   active |= WARN_RH_LOW  -> switch it on      active &= ~WARN_RH_LOW -> off
//
// v1.2.0: some are NOTICES, not warnings: worth knowing, nothing to fix. Batch 1
// had RH_HIGH up 96 % of the time - a warning that's always on gets ignored.
// Notices are said once (Serial, the log, one phone message a batch) and
// listed on the screen and dashboard, but the OLED doesn't jump to them and the
// status line's "!" count leaves them out. WARN_NOTICES says which bits they are.

#pragma once
#include <Arduino.h>

constexpr uint16_t WARN_TEMP_LOW    = 1 << 0;   // bit 0: heater flat out, fan at its minimum, air still too cold
constexpr uint16_t WARN_TEMP_HIGH   = 1 << 1;   // bit 1: heater off, air still too warm (it can't cool)
constexpr uint16_t WARN_AIR_DAMP    = 1 << 2;   // bit 2: NOTICE - too damp, and nothing left to give (was RH_HIGH)
constexpr uint16_t WARN_RH_LOW      = 1 << 3;   // bit 3: fan at its minimum, aim shifted cooler, still too dry
constexpr uint16_t WARN_MOULD       = 1 << 4;   // bit 4: very damp for hours
constexpr uint16_t WARN_NO_WEIGHT   = 1 << 5;   // bit 5: no usable weight - the phase ends on time
constexpr uint16_t WARN_WEIGHT_JUMP = 1 << 6;   // bit 6: the weight stepped suddenly and stayed there
constexpr uint16_t WARN_WEIGHT_POOR = 1 << 7;   // bit 7: weighing integrity POOR - time rules took over
constexpr uint16_t WARN_SCALE_DRIFT = 1 << 8;   // bit 8: end-of-batch check: the zero drifted too far
constexpr uint16_t WARN_SLOW_DRYING = 1 << 9;   // bit 9: weight goal not reached in 1.5 x the timed hours
constexpr uint16_t WARN_GOAL_HIGH   = 1 << 10;  // bit 10: NOTICE - the drying curve heads for less than the goal
constexpr uint8_t  WARN_COUNT       = 11;

constexpr uint16_t WARN_NOTICES = WARN_AIR_DAMP | WARN_GOAL_HIGH;

// Bits 0-4 come from ClimateControl, bits 5-10 from Progress. main.cpp ORs them together.
constexpr uint8_t WARN_CLIMATE_COUNT = 5;

// Indexed by bit number. Short names for the log/screen (no spaces or commas: CSV).
constexpr const char* WARN_NAME[WARN_COUNT] = {
  "TEMP_LOW", "TEMP_HIGH", "AIR_DAMP", "RH_LOW", "MOULD_RISK",
  "NO_WEIGHT", "WEIGHT_JUMP", "WEIGHT_POOR", "SCALE_DRIFT", "SLOW_DRYING", "GOAL_HIGH",
};
constexpr const char* WARN_TEXT[WARN_COUNT] = {
  "heater flat out with the fan at its minimum, air still over 1 C below the aim (cold room?)",
  "heater off, air still over 2 C above the aim (warm room - the box can't cool)",
  "the room air is damp: humidity above the band with nothing more to give - drying is slower",
  "fan at its minimum and the aim shifted cooler, humidity still below the band (dry room: case-hardening "
  "risk - a bowl of water in the box helps)",
  "humidity over 80 % for 2 h (mould risk - check the meat)",
  "no usable weight (scale missing, not calibrated, or no start weight) - finishing on TIME",
  "the weight stepped suddenly and stayed (a strip fell? the rack moved?) - counted against integrity",
  "weighing integrity POOR for 30 min - the timed rules have taken over until it recovers",
  "end-of-batch check: the empty rack's zero drifted more than allowed - check the scale mount",
  "the weight goal still isn't reached after 1.5 x the timed hours - check the meat and the scale",
  "in this air the drying curve heads for less than this phase's goal: it'll finish when drying stalls",
};
