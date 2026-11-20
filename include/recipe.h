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
  float   tempC;         // air temperature the heater aims for
  float   rhLow;         // humidity band: below this the fan slows down (too dry = case-hardening)
  float   rhHigh;        //                above this the fan speeds up (too damp)
  uint8_t fanMinPct;     // the fan never goes below this in the phase...
  uint8_t fanMaxPct;     // ...or above this
  uint8_t fanStartPct;   // where the fan starts when the phase begins
};

// One row per drying phase, in order. The fan numbers are for the strong
// PVA080G12Q: about 20 % already moves the ~9 CFM the box needs.
//                                 temp   rhLow  rhHigh  fanMin fanMax fanStart
constexpr PhaseTargets RECIPE_DRYING1   { 23.0f, 50.0f, 60.0f,   20,    60,    30 };  // surface dry
constexpr PhaseTargets RECIPE_DRYING2   { 27.5f, 40.0f, 50.0f,   20,    50,    25 };  // main drying
constexpr PhaseTargets RECIPE_FINISHING { 25.0f, 45.0f, 55.0f,   20,    40,    20 };  // let the middle catch up

// The targets for a drying phase, or nullptr ("nothing") for any other phase.
// Returning a POINTER (an address, written with *) lets us say "there are no
// targets" with nullptr, which a plain struct can't do.
inline const PhaseTargets* targetsFor(Batch::Phase p) {
  switch (p) {
    case Batch::Phase::Drying1:   return &RECIPE_DRYING1;    // & = "the address of"
    case Batch::Phase::Drying2:   return &RECIPE_DRYING2;
    case Batch::Phase::Finishing: return &RECIPE_FINISHING;
    default:                      return nullptr;
  }
}
