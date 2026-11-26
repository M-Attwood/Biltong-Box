// settings.cpp - see settings.h for the behaviour.

#include "settings.h"
#include "config.h"
#include "profile.h"
#include <Preferences.h>

// The live values start as the defaults, so they're right even before begin().
LiveSettings live = {
  { RECIPE_DRYING1, RECIPE_DRYING2, RECIPE_FINISHING },
  { PROFILE_LOSS[0], PROFILE_LOSS[1], PROFILE_LOSS[2] },
  static_cast<float>(DRYING1_HOURS),
  static_cast<float>(DRYING2_GOAL_PCT),
  HEATER_KP,
  HEATER_TI_S / 60.0f,
  AIM_SHIFT_MAX_C,
  STALL_PTS_PER_DAY,
  static_cast<float>(FAN_STEP_PCT),
  static_cast<float>(FAN_STEP_MAX_PCT),
  static_cast<float>(FAN_STEP_SAMPLES) * CONTROL_SAMPLE_MS / 1000.0f,
};

namespace {
// Where each setting lives: most are floats, the fan minimums are bytes.
enum class Kind : uint8_t { F32, U8 };

struct Entry {
  SettingInfo info;
  Kind        kind;
  void*       ptr;       // the field in `live` it reads and writes
  float       def;       // its default (from config.h / recipe.h / profile.h)
};

// One row per setting. The keys are also the flash keys, so they must stay
// short (15 characters at most) and never be reused for something else.
//   key          group                 label                       unit         min    max    step  dp
const Entry TABLE[] = {
  {{"d1_aim",    "Drying 1 (surface)", "Air aim (at least; 0 = no heat)", "\xC2\xB0" "C", 0, MAX_AIR_C - 3, 0.5f, 1}, Kind::F32, &live.recipe[0].tempC, RECIPE_DRYING1.tempC},
  {{"d1_rhlo",   "Drying 1 (surface)", "Humidity band, low",       "%",          30,    85,    1,     0}, Kind::F32, &live.recipe[0].rhLow,     RECIPE_DRYING1.rhLow},
  {{"d1_rhhi",   "Drying 1 (surface)", "Humidity band, high",      "%",          35,    90,    1,     0}, Kind::F32, &live.recipe[0].rhHigh,    RECIPE_DRYING1.rhHigh},
  {{"d1_fanmin", "Drying 1 (surface)", "Fan minimum",              "%",          15,    60,    1,     0}, Kind::U8,  &live.recipe[0].fanMinPct, RECIPE_DRYING1.fanMinPct},
  {{"d2_aim",    "Drying 2",           "Air aim",                  "\xC2\xB0" "C", 18,  MAX_AIR_C - 3, 0.5f, 1}, Kind::F32, &live.recipe[1].tempC,     RECIPE_DRYING2.tempC},
  {{"d2_rhlo",   "Drying 2",           "Humidity band, low",       "%",          30,    85,    1,     0}, Kind::F32, &live.recipe[1].rhLow,     RECIPE_DRYING2.rhLow},
  {{"d2_rhhi",   "Drying 2",           "Humidity band, high",      "%",          35,    90,    1,     0}, Kind::F32, &live.recipe[1].rhHigh,    RECIPE_DRYING2.rhHigh},
  {{"d2_fanmin", "Drying 2",           "Fan minimum",              "%",          15,    60,    1,     0}, Kind::U8,  &live.recipe[1].fanMinPct, RECIPE_DRYING2.fanMinPct},
  {{"fi_aim",    "Finishing",          "Air aim",                  "\xC2\xB0" "C", 18,  MAX_AIR_C - 3, 0.5f, 1}, Kind::F32, &live.recipe[2].tempC,     RECIPE_FINISHING.tempC},
  {{"fi_rhlo",   "Finishing",          "Humidity band, low",       "%",          30,    85,    1,     0}, Kind::F32, &live.recipe[2].rhLow,     RECIPE_FINISHING.rhLow},
  {{"fi_rhhi",   "Finishing",          "Humidity band, high",      "%",          35,    90,    1,     0}, Kind::F32, &live.recipe[2].rhHigh,    RECIPE_FINISHING.rhHigh},
  {{"fi_fanmin", "Finishing",          "Fan minimum",              "%",          15,    60,    1,     0}, Kind::U8,  &live.recipe[2].fanMinPct, RECIPE_FINISHING.fanMinPct},
  {{"loss_wet",  "Profiles and phases", "WET: weight to lose",     "%",          30,    70,    1,     0}, Kind::F32, &live.profileLoss[0],      PROFILE_LOSS[0]},
  {{"loss_med",  "Profiles and phases", "MEDIUM: weight to lose",  "%",          30,    70,    1,     0}, Kind::F32, &live.profileLoss[1],      PROFILE_LOSS[1]},
  {{"loss_dry",  "Profiles and phases", "DRY: weight to lose",     "%",          30,    70,    1,     0}, Kind::F32, &live.profileLoss[2],      PROFILE_LOSS[2]},
  {{"d1_hours",  "Profiles and phases", "Drying 1 lasts",          "h",           1,    48,    0.5f,  1}, Kind::F32, &live.drying1Hours,        static_cast<float>(DRYING1_HOURS)},
  {{"d2_goal",   "Profiles and phases", "Drying 2 ends at",        "% of target", 50,   95,    1,     0}, Kind::F32, &live.drying2GoalPct,      static_cast<float>(DRYING2_GOAL_PCT)},
  {{"kp",        "Heater PI loop",     "Kp: heat per C below aim", "%/\xC2\xB0" "C", 1, 100,   0.5f,  1}, Kind::F32, &live.heaterKp,            HEATER_KP},
  {{"ti",        "Heater PI loop",     "Ti: integral time",        "min",         1,   120,    0.5f,  1}, Kind::F32, &live.heaterTiMin,         HEATER_TI_S / 60.0f},
  {{"aim_shift", "Climate controller", "Warm / cool shift, at most", "\xC2\xB0" "C", 0,   3,    0.5f,  1}, Kind::F32, &live.aimShiftMaxC,        AIM_SHIFT_MAX_C},
  {{"fan_step",  "Climate controller", "Fan: smallest step",       "%",           1,    10,    1,     0}, Kind::F32, &live.fanStepPct,          static_cast<float>(FAN_STEP_PCT)},
  {{"fan_stepmax","Climate controller", "Fan: biggest step",       "%",           2,    30,    1,     0}, Kind::F32, &live.fanStepMaxPct,       static_cast<float>(FAN_STEP_MAX_PCT)},
  {{"fan_period","Climate controller", "Decides every",            "s",          30,   600,   10,     0}, Kind::F32, &live.fanPeriodS,          FAN_STEP_SAMPLES * CONTROL_SAMPLE_MS / 1000.0f},
  {{"stall",     "Profiles and phases", "Stalled below (0 = never)", "pts/day",    0,     5,    0.5f,  1}, Kind::F32, &live.stallPtsPerDay,      STALL_PTS_PER_DAY},
};
constexpr uint8_t COUNT = sizeof(TABLE) / sizeof(TABLE[0]);

Preferences prefs;
uint16_t    changes = 0;

void write(uint8_t i, float v) {
  if (TABLE[i].kind == Kind::U8) *static_cast<uint8_t*>(TABLE[i].ptr) = static_cast<uint8_t>(lroundf(v));
  else                           *static_cast<float*>(TABLE[i].ptr)   = v;
}
}  // namespace

namespace Settings {

uint8_t count() { return COUNT; }
const SettingInfo& info(uint8_t i) { return TABLE[i].info; }
float defaultValue(uint8_t i) { return TABLE[i].def; }

float value(uint8_t i) {
  if (TABLE[i].kind == Kind::U8) return *static_cast<const uint8_t*>(TABLE[i].ptr);
  return *static_cast<const float*>(TABLE[i].ptr);
}

int8_t find(const char* key) {
  for (uint8_t i = 0; i < COUNT; i++) if (strcmp(TABLE[i].info.key, key) == 0) return i;
  return -1;
}

const char* check(uint8_t i, float v) {
  const SettingInfo& s = TABLE[i].info;
  if (isnan(v))                                  return "not a number";
  if (v < s.min - 0.001f || v > s.max + 0.001f)  return "out of range";

  // Pairs that must stay in order. The band needs room for the fan to settle in.
  for (uint8_t k = 0; k < 3; k++) {
    if (TABLE[i].ptr == &live.recipe[k].rhLow  && v > live.recipe[k].rhHigh - 5) return "must be at least 5 below the high end of the band";
    if (TABLE[i].ptr == &live.recipe[k].rhHigh && v < live.recipe[k].rhLow + 5)  return "must be at least 5 above the low end of the band";
  }
  if (TABLE[i].ptr == &live.recipe[0].tempC && v > 0.0f && v < 18.0f) return "0 (no heat), or 18 and up";
  if (TABLE[i].ptr == &live.fanStepPct    && v > live.fanStepMaxPct) return "can't be bigger than the biggest step";
  if (TABLE[i].ptr == &live.fanStepMaxPct && v < live.fanStepPct)    return "can't be smaller than the smallest step";
  return nullptr;
}

void begin() {
  prefs.begin("biltongtune", /*readOnly=*/false);
  uint8_t loaded = 0;
  for (uint8_t i = 0; i < COUNT; i++) {
    if (!prefs.isKey(TABLE[i].info.key)) continue;              // never changed: keep the default
    const float v = prefs.getFloat(TABLE[i].info.key, TABLE[i].def);
    if (check(i, v) == nullptr) { write(i, v); loaded++; }      // a saved value that's still allowed
  }
  if (loaded) Serial.printf("Settings: %u changed from the defaults (see the Under the hood page)\n", loaded);
}

const char* set(uint8_t i, float v) {
  const char* why = check(i, v);
  if (why) return why;
  const SettingInfo& s = TABLE[i].info;
  const float before = value(i);
  write(i, v);
  prefs.putFloat(s.key, value(i));
  changes++;
  Serial.printf("Setting: %s - %s %.*f -> %.*f %s\n", s.group, s.label, s.decimals, before, s.decimals, value(i), s.unit);
  return nullptr;
}

void resetAll() {
  prefs.clear();                                   // forget every saved value
  for (uint8_t i = 0; i < COUNT; i++) write(i, TABLE[i].def);
  changes++;
  Serial.println("Settings: all back to their defaults");
}

uint16_t changeCount() { return changes; }

}  // namespace Settings

uint8_t profileLoss(Profile p) {
  return static_cast<uint8_t>(lroundf(live.profileLoss[profileIndex(p)]));
}

const PhaseTargets* targetsFor(Batch::Phase p) {
  switch (p) {
    case Batch::Phase::Drying1:   return &live.recipe[0];   // & = "the address of"
    case Batch::Phase::Drying2:   return &live.recipe[1];
    case Batch::Phase::Finishing: return &live.recipe[2];
    default:                      return nullptr;
  }
}
