// progress.h - decides when each drying phase is finished, and moves the
// batch on (Batch::advance()).
//
//   1. Start weight: after START the rack settles for 2 min, then 1 min of
//      readings is averaged. That's the meat's starting weight, saved with
//      the batch (power-cut safe).
//   2. Every minute: the minute's average weight -> % lost so far.
//   3. The rules (recipe.h): Drying 1 by time; Drying 2 and Finishing by
//      weight loss, which must hold for 10 min (a bumped rack can't trigger it).
//   4. No scale - none fitted, not calibrated, missing, or no start weight in
//      the first hour - and Drying 2 / Finishing run on time instead. If the
//      scale drops out mid-batch, time takes over; when it's back, weight does.
//   5. Settle: after anything that shakes the rack or the reading (START, a
//      pause, a fault, a reboot, the scale coming back) weight is ignored for
//      2 min.
//
// Everything runs on the BATCH clock, so the bench speed-up ('s') speeds it up too.

#pragma once
#include <Arduino.h>
#include "batch.h"
#include "config.h"
#include "scale.h"
#include "averager.h"
#include "slow_flag.h"

class Progress {
public:
  void update(Batch& batch, const Scale& scale);   // call every loop(), after batch.update()

  float   lossPct() const  { return lossPct_; }     // % of the start weight lost (NAN = unknown)
  bool    byWeight() const { return byWeight_; }    // true = weight rules, false = time rules right now
  uint8_t warnings() const;                         // WARN_NO_WEIGHT or 0

private:
  void reset();
  void takeWeightSample(Batch& batch, const Scale& scale, uint32_t t);
  void onMinuteWeight(Batch& batch, float grams, uint32_t t);
  void checkPhaseEnd(Batch& batch);
  void moveOn(Batch& batch, const char* why);

  Batch::Phase prevPhase_   = Batch::Phase::Ready;
  bool         prevScaleOk_ = false;
  uint32_t     settleUntil_ = 0;    // batch-clock ms; weight is ignored until then
  uint32_t     lastSampleT_ = 0;
  Averager     minuteAvg_;

  float lossPct_  = NAN;
  bool  byWeight_ = false;
  bool  toldNoStartWeight_ = false;   // so these messages are only printed once
  bool  toldEmptyRack_     = false;

  // The phase's weight goal: on once it has held for WEIGHT_CONFIRM_MS.
  SlowFlag goalReached_{ WEIGHT_CONFIRM_MS, 0 };

  // The NO_WEIGHT alert: drying without usable weight (batch clock).
  SlowFlag noWeight_{ NO_WEIGHT_ON_MS, NO_WEIGHT_OFF_MS };
  void updateNoWeight(bool condition, uint32_t t);
};
