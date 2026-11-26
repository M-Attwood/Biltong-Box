// alerts.h - decides WHAT to tell your phone, and when (step 14). ntfy.h does
// the sending; this file is the rules.
//
// It watches the box from the outside, once per loop(), and sends a message
// when something CHANGES ("edge detection": remember last loop's value,
// compare with this loop's - the same idea as the button's press detection):
//
//   batch started                         low       profile, start weight
//   next phase (DRYING 2, FINISHING)      default   % lost and hours so far
//   25 / 50 / 75 % of the way (by weight) low
//   DONE                                  high      ready to take out
//   fault raised                          urgent    what's wrong, what the box did about it
//   fault cleared                         default
//   door open 10 min while drying         high      the batch is paused, no heat
//   a new warning                         default   each one at most every 6 h
//   restarted in the middle of a batch    high      power cut or reboot, and where it carried on
//
// Faults and warnings only count while a batch is running: a hiccup while the
// box sits empty in READY isn't worth buzzing your phone about.

#pragma once
#include <Arduino.h>
#include "batch.h"
#include "profile.h"
#include "warnings.h"
#include "ntfy.h"

// Everything the rules look at, collected by main.cpp once per loop.
struct AlertInputs {
  Batch::Phase phase;          // the real phase (PAUSED / FAULT included)
  Batch::Phase dryingPhase;    // the phase underneath a PAUSED / FAULT
  Profile      profile;
  uint8_t      faultCode;      // 0 = none
  float        lossPct;        // % of the start weight lost (NAN = unknown)
  float        startG;         // NAN = no start weight
  float        batchHours;
  float        tempC;          // NAN = no reading
  float        rh;
  uint16_t     warnings;       // WARN_ bit flags
  float        plateauPct;     // where the drying curve is heading (NAN = no forecast yet)
};

class PhoneAlerts {
public:
  // setup(), after the batch has been restored: a batch that was running
  // before the restart gets a "restarted" message.
  void begin(const AlertInputs& now, const char* restartReason, Ntfy& ntfy);
  void update(const AlertInputs& in, Ntfy& ntfy);   // every loop()

private:
  void onPhaseChange(const AlertInputs& in, Ntfy& ntfy);
  void checkFault(const AlertInputs& in, Ntfy& ntfy);
  void checkDoor(const AlertInputs& in, Ntfy& ntfy);
  void checkWarnings(const AlertInputs& in, Ntfy& ntfy);
  void checkMilestones(const AlertInputs& in, Ntfy& ntfy);
  static uint8_t quarterOfTheWay(const AlertInputs& in);   // 0-3: how many quarters of the target loss are done

  bool         started_   = false;              // begin() has run
  Batch::Phase lastDry_   = Batch::Phase::Ready;
  uint8_t      lastFault_ = 0;
  uint16_t     lastWarnings_ = 0;
  uint8_t      milestone_ = 0;                   // quarters already reported
  uint32_t     pausedSinceMs_ = 0;
  bool         wasPaused_      = false;
  bool         doorAlertSent_  = false;
  uint16_t     warnSentOnce_   = 0;              // bit set = that warning has been sent this batch
  uint32_t     warnSentMs_[WARN_COUNT] = {};     // when each warning was last sent
};
