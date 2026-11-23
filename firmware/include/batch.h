// batch.h - the batch state machine: which phase the box is in, and the
// rules for moving between phases.
//
//   READY ──start──► DRYING 1 ──► DRYING 2 ──► FINISHING ──► DONE
//     ▲                 │            │             │           │
//     └──────── stop ───┴────────────┴─────────────┴───────────┘
//
//   Any drying phase ──pause──► PAUSED ──resume──► back to that phase
//   Any phase        ──fault──► FAULT  ──clear───► back to that phase
//
// The batch only keeps the clocks and the phase. It doesn't decide WHEN a
// phase is finished: Progress (progress.h) does that, from weight loss or
// time, and calls advance().

#pragma once
#include <Arduino.h>
#include "config.h"
#include "profile.h"

class Batch {
public:
  enum class Phase : uint8_t { Ready, Drying1, Drying2, Finishing, Done, Paused, Fault };

  void begin();
  void update();   // call every loop(): runs the batch and phase clocks

  // Commands. Each one checks it's allowed in the current phase,
  // and is silently ignored if not (e.g. start() while already drying).
  void selectNextProfile();   // READY only
  void selectProfile(Profile p);   // READY only: straight to this one
  void start();               // READY -> DRYING 1
  void stop();                // anything -> READY
  void pause();               // drying phase -> PAUSED
  void resume();              // PAUSED -> the phase it was in
  void fault(uint8_t code);   // anything -> FAULT
  void clearFault();          // FAULT -> the phase it was in
  void advance();             // drying phase -> the next one (Finishing -> DONE). Progress calls it

  // The start weight and the box air temperature when it was taken (saved with the batch).
  void setStartWeight(float grams, float tempC) { startWeightG_ = grams; startTempC_ = tempC; }

  // The weighing's running totals (progress.cpp). They live here so they're
  // saved with the batch: a power cut mustn't wipe what the weighing has learned.
  struct WeighTotals {
    float startUncG    = SCALE_STILL_TOL_G / 2.0f;   // +- how sure the start weight is
    float fallCorrG    = 0.0f;   // grams added back: falls faster than meat can dry
    float implausibleG = 0.0f;   // all drift that drying can't explain (for integrity)
    float jumpsSq      = 0.0f;   // sum of the squares of the jumps believed (for integrity)
  };
  WeighTotals&       weighTotals()       { return weigh_; }   // Progress changes them...
  const WeighTotals& weighTotals() const { return weigh_; }   // ...everyone else only reads
  void setSpeed(uint16_t times)    { speed_ = times; }          // bench speed-up, 1 = real time

  // Read-only views for the rest of the program (LEDs, later the dashboard).
  Phase    phase() const        { return phase_; }
  Phase    displayPhase() const;   // the drying phase to show, even while PAUSED or FAULT
  Profile  profile() const      { return profile_; }
  uint8_t  faultCode() const    { return faultCode_; }
  uint32_t phaseMs() const      { return phaseMs_; }
  uint32_t batchMs() const      { return batchMs_; }
  float    startWeightG() const { return startWeightG_; }   // NAN = no start weight (this batch runs on time)
  float    startTempC() const   { return startTempC_; }     // NAN = not known (no temperature correction)
  uint16_t speed() const        { return speed_; }

  static const char* phaseName(Phase p);
  static bool isDrying(Phase p);

  // ---- Saving / power-cut resume ----
  // The minimum needed to carry on after a power cut. PAUSED and FAULT are never
  // saved: they're worked out again from the switches and sensors after boot.
  struct Snapshot {
    Phase    phase;          // READY, a drying phase, or DONE
    Profile  profile;
    uint32_t phaseMs;        // time already spent in that phase
    uint32_t batchMs;        // time since START (pauses included, power-off time not)
    float    startWeightG;   // the meat's weight at the start (NAN = not taken)
    float    startTempC;     // the box air temperature at that moment (NAN = not known)
    WeighTotals weigh;       // the weighing's running totals
  };
  Snapshot snapshot() const;
  void     restore(const Snapshot& s);   // call once, after begin(), with what was saved

private:
  void enter(Phase next);   // the ONE place the phase changes (so every change is logged)

  Phase    phase_     = Phase::Ready;
  Phase    resumeTo_  = Phase::Ready;   // where to go back to after PAUSED / FAULT
  Profile  profile_   = Profile::Medium;
  uint8_t  faultCode_ = 0;

  uint32_t phaseMs_    = 0;   // time spent in the current drying phase (frozen while paused)
  uint32_t batchMs_    = 0;   // the batch clock: time since START, keeps running while paused
  uint32_t lastUpdate_ = 0;
  float    startWeightG_ = NAN;
  float    startTempC_   = NAN;
  WeighTotals weigh_;
  uint16_t speed_        = 1;
};
