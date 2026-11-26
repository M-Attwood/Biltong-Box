// recipe.h - the drying recipe (PLAN.md section 5) as numbers the controller uses.
// Header-only, like profile.h: it holds data, plus one tiny lookup function.
//
// Each drying phase has an air temperature to aim for, a humidity band to stay
// inside, and the range the fan may use to get there. These are STARTING values:
// tune them from the batch logs after the first real batches.

#pragma once
#include <Arduino.h>
#include "batch.h"

struct PhaseTargets {
  float   tempC;         // air temperature the heater aims for (0 = this phase doesn't heat).
                         // The climate controller may shift it a little (climate_control.h)
  float   rhLow;         // humidity band: below this the fan slows down (too dry = case-hardening)
  float   rhHigh;        //                above this the fan speeds up (too damp)
  uint8_t fanMinPct;     // the fan never goes below this in the phase...
  uint8_t fanMaxPct;     // ...or above this
  uint8_t fanStartPct;   // where the fan starts when the phase begins
};

// One row per drying phase, in order: the DEFAULTS. The live values are in
// `live.recipe` (settings.h) and can be changed on the Under the hood page.
// The fan numbers are for the strong PVA080G12Q: about 20 % already moves the
// ~9 CFM the box needs. v1.1.0: no fan ceiling (100 % everywhere). Batch 1
// showed phase 1 drips a lot and the air stays damp; the fan controller's dry
// cap (climate_control.h), not a fixed ceiling, is what guards against
// case-hardening.
// Drying 1's 23 C is a FLOOR: it only heats a room colder than that (batch 1's
// room was warmer, so its heater stayed off), and it never warns "too warm".
// The simulation (tools/climate_sim.py) found the floor helps in cooler rooms.
//                                 temp   rhLow  rhHigh  fanMin fanMax fanStart
constexpr PhaseTargets RECIPE_DRYING1   { 23.0f, 50.0f, 60.0f,   20,   100,    30 };  // surface dry
constexpr PhaseTargets RECIPE_DRYING2   { 27.5f, 40.0f, 50.0f,   20,   100,    25 };  // main drying
constexpr PhaseTargets RECIPE_FINISHING { 25.0f, 45.0f, 55.0f,   20,   100,    20 };  // let the middle catch up

// ---- When each phase ends (PLAN section 5) ----
// With a working scale:
//   Drying 1  -> after DRYING1_HOURS (surface drying is about time, not weight)
//   Drying 2  -> once DRYING2_GOAL_PCT % of the profile's target loss is lost
//   Finishing -> once the full target loss is lost
// Without one (or while it's missing): Drying 2 and Finishing run for these
// hours instead. They're GUESSES from PLAN's "3-5 days": refine them from the logs.
constexpr uint32_t DRYING1_HOURS    = 12;
constexpr uint8_t  DRYING2_GOAL_PCT = 80;
//                                                          wet  medium  dry
constexpr uint16_t NO_SCALE_DRYING2_HOURS[PROFILE_COUNT]   = { 48,   66,   84 };
constexpr uint16_t NO_SCALE_FINISHING_HOURS[PROFILE_COUNT] = { 12,   18,   24 };

// The LIVE targets for a drying phase, or nullptr ("nothing") for any other
// phase. Returning a POINTER (an address, written with *) lets us say "there
// are no targets" with nullptr, which a plain struct can't do. It's in
// settings.cpp, next to the live values it points at.
const PhaseTargets* targetsFor(Batch::Phase p);
