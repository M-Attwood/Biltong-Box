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
// Lesson 1: drying phases advance on short demo timers (seconds).
// Lesson 7 replaces the timers with the real rules (weight loss, time, humidity).

#pragma once
#include <Arduino.h>
#include "profile.h"

class Batch {
public:
  enum class Phase : uint8_t { Ready, Drying1, Drying2, Finishing, Done, Paused, Fault };

  void begin();
  void update();   // call every loop(): moves the timed phases along

  // Commands. Each one checks it's allowed in the current phase,
  // and is silently ignored if not (e.g. start() while already drying).
  void selectNextProfile();   // READY only
  void start();               // READY -> DRYING 1
  void stop();                // anything -> READY
  void pause();               // drying phase -> PAUSED
  void resume();              // PAUSED -> the phase it was in
  void fault(uint8_t code);   // anything -> FAULT
  void clearFault();          // FAULT -> the phase it was in

  // Read-only views for the rest of the program (LEDs, later the dashboard).
  Phase    phase() const        { return phase_; }
  Phase    displayPhase() const;   // the drying phase to show, even while PAUSED or FAULT
  Profile  profile() const      { return profile_; }
  uint8_t  faultCode() const    { return faultCode_; }
  uint32_t phaseMs() const      { return phaseMs_; }
  uint32_t batchMs() const      { return batchMs_; }

  static const char* phaseName(Phase p);
  static bool isDrying(Phase p);

  // ---- Saving / power-cut resume ----
  // The minimum needed to carry on after a power cut. PAUSED and FAULT are never
  // saved: they're worked out again from the switches and sensors after boot.
  struct Snapshot {
    Phase    phase;     // READY, a drying phase, or DONE
    Profile  profile;
    uint32_t phaseMs;   // time already spent in that phase
    uint32_t batchMs;   // time since START (pauses included, power-off time not)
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
};
