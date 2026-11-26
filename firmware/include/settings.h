// settings.h - the numbers you can change from the dashboard's "Under the hood"
// page, while the box runs (v1.1.0).
//
// Each one has a default (the value written in config.h / recipe.h /
// profile.h), a range, and its LIVE value in `live`. The rest of the firmware
// reads `live` instead of the constants, so a change takes effect straight
// away. Changes are saved to flash, so they survive a restart; "reset all"
// brings the defaults back.
//
// What is NOT here, on purpose: the 35 C ceiling, the interlocks, the watchdog
// and the fault handling. Safety can't be switched off from a web page.
//
// Only loop() changes `live` (Settings::set / reset). The web task asks for
// changes through a queue (web_dashboard.h), never directly.

#pragma once
#include <Arduino.h>
#include "recipe.h"

struct LiveSettings {
  PhaseTargets recipe[3];        // Drying 1, Drying 2, Finishing (recipe.h)
  float profileLoss[3];          // WET, MEDIUM, DRY: % of the start weight to lose
  float drying1Hours;            // surface drying runs this long
  float drying2GoalPct;          // Drying 2 ends at this % of the target loss
  float heaterKp;                // PI: % heat per C below the aim
  float heaterTiMin;             // PI: integral time, minutes
  float aimShiftMaxC;            // the climate controller may shift the aim this far, +- C (v1.2.0)
  float stallPtsPerDay;          // out of reach and losing less than this in 24 h = stalled (0 = never)
  float fanStepPct;              // fan controller: the smallest step
  float fanStepMaxPct;           // ...the biggest, after doubling
  float fanPeriodS;              // ...how often it decides (on that long's average)
};
extern LiveSettings live;

// How one setting is described to the web page.
struct SettingInfo {
  const char* key;       // short name: the flash key and the web field (<= 15 characters)
  const char* group;     // heading it's shown under
  const char* label;
  const char* unit;
  float min, max, step;
  uint8_t decimals;
};

namespace Settings {
  void begin();                                  // setup(): load any saved values
  uint8_t count();
  const SettingInfo& info(uint8_t i);
  float value(uint8_t i);
  float defaultValue(uint8_t i);
  int8_t find(const char* key);                  // -1 = no such setting

  // Is this value allowed? nullptr = yes, else the reason (for the web page).
  const char* check(uint8_t i, float v);
  // Change it (loop() only): checks, applies, saves, logs. Returns check()'s answer.
  const char* set(uint8_t i, float v);
  void resetAll();                               // defaults back, saved values wiped

  uint16_t changeCount();                        // goes up on every change (so others can re-read)
}

// A profile's live target loss, in %. Replaces PROFILE_LOSS[...] everywhere.
uint8_t profileLoss(Profile p);
