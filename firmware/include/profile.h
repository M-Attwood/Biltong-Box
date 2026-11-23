// profile.h - the three drying profiles (wet / medium / dry).
// Header-only: it holds data, plus one tiny helper function.

#pragma once
#include <Arduino.h>

enum class Profile : uint8_t { Wet, Medium, Dry };
constexpr uint8_t PROFILE_COUNT = 3;

// Indexed by Profile. Target weight loss comes from the recipe in PLAN.md.
constexpr const char* PROFILE_NAME[PROFILE_COUNT] = { "WET", "MEDIUM", "DRY" };
constexpr uint8_t     PROFILE_LOSS[PROFILE_COUNT] = { 45, 52, 62 };  // % weight lost: the DEFAULTS

// The LIVE target (it can be changed on the Under the hood page). Use this,
// not PROFILE_LOSS. In settings.cpp.
uint8_t profileLoss(Profile p);

// `inline` lets a function live in a header that several .cpp files include,
// without the linker complaining that it's defined more than once.
inline Profile nextProfile(Profile p) {
  return static_cast<Profile>((static_cast<uint8_t>(p) + 1) % PROFILE_COUNT);
}

inline uint8_t profileIndex(Profile p) { return static_cast<uint8_t>(p); }
