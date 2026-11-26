// progress.h - decides when each drying phase is finished, moves the batch on
// (Batch::advance()), and says how far to trust the weighing.
//
//   1. Start weight: taken by the two-press start in main.cpp (fresh zero with
//      the rack empty, then the meat hung, each once the reading is still) and
//      handed over with the batch (saved, power-cut safe).
//   2. Every minute: the MEDIAN of that minute's 60 one-second readings. A
//      bump or a hand on the rack for 20 s doesn't move a median. Each reading
//      is first corrected for temperature: the scale reads ~5 g less per C
//      warmer than at the start weight (SCALE_TEMP_G_PER_C), so that's added back.
//   3. Jumps: a minute-to-minute step bigger than drying could ever do is held
//      back. Gone again within 5 minutes -> ignored. Still there -> believed:
//      - MEAT_STEP_G or more (v1.2.0) = meat taken off or hung on. Taken off:
//        the start weight is scaled by after/before (what's left dried like the
//        rest), so "% lost" carries on for the meat still hanging. Hung on: its
//        weight is added to the start weight (it's fresh). Logged, not counted
//        against integrity. (Batch 1: a strip taken off at 88.7 h made the
//        weighing POOR, the time rules took over and the batch said DONE.)
//      - smaller (a strip fell? the rack moved?) -> counted against integrity,
//        and the WEIGHT_JUMP alert comes up.
//   4. The decision value: the median of the last 15 accepted minutes. % lost
//      = (start - that) / start.
//   5. Drift clamp: meat can't lose more than DRY_RATE_MAX_PCT_H an hour. When
//      the 15-minute trend falls faster than that - and it's SURE (beyond
//      DRIFT_SURE_SE standard errors of the trend) - the impossible part is
//      added back, minute by minute (a mount slipping down would otherwise
//      look like fast drying and end the batch early). Falls only: a rising
//      reading can only make a batch run longer, and clamping rises would
//      ratchet a wobbly mount towards "done" (simulated: up to +3.6 points).
//   6. Integrity: +- points of % lost, from what can be MEASURED - the start
//      reading's spread, how much the last 15 minutes scatter around their
//      straight-line trend, every jump believed, all the drift drying can't
//      explain (rising, or falling too fast - even after the clamp, the truth
//      is unknown), and how far off the temperature correction could be
//      (degrees from the start x SCALE_TEMP_UNCERT_G_PER_C). Graded GOOD /
//      FAIR / POOR. What it can't see: a slow creep hidden inside a believable
//      drying rate - the end-of-batch zero check measures that afterwards.
//      The running totals are kept in the Batch, so they're saved with it.
//   7. The rules (recipe.h): Drying 1 by time; Drying 2 and Finishing by
//      weight loss, which must hold for 30 min.
//   8. No scale - none fitted, not calibrated, or missing at START - and
//      Drying 2 / Finishing run on time instead. If the scale drops out
//      mid-batch, time takes over; when it's back, weight does.
//   9. Settle: after anything that shakes the rack or the reading (START, a
//      pause, a fault, a reboot, the scale coming back) weight is ignored for
//      2 min.
//  10. End-of-batch zero check, in DONE, automatic. Unloading the rack makes
//      the reading drop; once it's still and below END_EMPTY_FRAC of what the
//      finished meat weighs, the empty rack is weighed as the weighing sees it
//      (temperature-corrected, plus the clamp's grams). It should be 0: what
//      it reads is how far the weighing was off at the end, so the real % lost
//      = shown + that / start. Strips come off one at a time, so each new still
//      reading replaces the last - the final one is the empty rack. Each goes
//      in the batch log; further off than END_ZERO_WARN_G -> SCALE_DRIFT.
//  12. The drying curve (v1.2.0). Every hour, the decision weight is kept, and
//      the last PLATEAU_WINDOW_H of them are fitted to W = floor + A x exp(-t/tau):
//      the weight heads for a FLOOR set by the air. For each of 40 time
//      constants (6 h to 240 h) that's a straight-line fit; the best one wins.
//      From it: where it's heading (plateauPct), and when it reaches the target
//      (etaTargetH). Batch 1 showed it needs a day of curve and still wanders
//      +-2 points, so it's a FORECAST: on its own it never ends a phase.
//        - GOAL_HIGH (a notice): the floor is PLATEAU_MARGIN_PT under the target
//          in 3 fits running.
//        - Stalled: the floor is under THIS PHASE's goal AND the last 24 h
//          gained less than live.stallPtsPerDay -> the phase ends there.
//      The hourly weights live in RAM: after a restart the forecast needs a
//      day to come back (the batch itself carries on).
//  11. Backups. Integrity POOR for 30 min -> the time rules take over
//      (WEIGHT_POOR) until it's been GOOD or FAIR for 30 min; and a POOR (or
//      not-yet-known) grade never counts towards a weight goal. A time floor:
//      weight can't end Drying 2 / Finishing before WEIGHT_FLOOR_PCT of their
//      timed hours. Still short of the goal after SLOW_DRYING_PCT of them ->
//      SLOW_DRYING (it keeps drying: check the meat and the scale).
//
// Everything runs on the BATCH clock, so the bench speed-up ('s') speeds it up too.

#pragma once
#include <Arduino.h>
#include "batch.h"
#include "config.h"
#include "scale.h"
#include "slow_flag.h"
#include "still_detector.h"

class Progress {
public:
  // Call every loop(), after batch.update(). tempC = box air now (NAN if the sensor is missing).
  void update(Batch& batch, const Scale& scale, float tempC);

  float    lossPct() const      { return lossPct_; }      // % of the start weight lost (NAN = unknown)
  bool     byWeight() const     { return byWeight_; }     // true = weight rules, false = time rules right now
  float    integrityPts() const { return integrityPts_; } // +- points of % lost (NAN = not known yet)
  char     grade() const        { return grade_; }        // 'G' good, 'F' fair, 'P' poor, '-' not yet
  uint16_t warnings() const;                              // WARN_ bits 5-10 (warnings.h)

  // The drying-curve forecast (item 12). NAN = not known (yet).
  float plateauPct() const  { return plateauPct_; }      // % lost the curve heads for
  float plateauTauH() const { return plateauTauH_; }     // its time constant, hours
  float etaTargetH() const  { return etaTargetH_; }      // hours until the target (NAN: unknown or out of reach)
  float lossPerDay() const  { return lossPerDay_; }      // points lost in the last 24 h
  bool  goalHigh() const    { return goalHigh_; }        // the floor is under the target (GOAL_HIGH)

  // The end-of-batch zero check (item 10).
  float endZeroG() const    { return endZeroG_; }     // the empty rack as the weighing saw it (NAN = not yet)
  float realLossPct() const { return realLossPct_; }  // % lost with that taken into account (NAN = unknown)
  const char* takeLogNote();                          // a row for the batch log, handed out once (nullptr = none)

private:
  void reset();
  void takeWeightSample(Batch& batch, const Scale& scale, uint32_t t);
  void onMinuteWeight(Batch& batch, float grams, uint32_t t);
  void accept(float grams, uint32_t t);
  float tempDiffC(const Batch& batch) const;   // box air now - at the start weight (NAN = unknown)
  void updateTrend(Batch& batch, float startG);   // noise, drift and the clamp
  void updateIntegrity(const Batch& batch, float startG, float tempDiffC);
  void checkPhaseEnd(Batch& batch);
  void checkEndZero(const Batch& batch, const Scale& scale);
  void moveOn(Batch& batch, const char* why);
  void meatStep(Batch& batch, float before, float after);
  void hourlyCurve(const Batch& batch, uint32_t t);
  bool stalled(const Batch& batch) const;

  Batch::Phase prevPhase_   = Batch::Phase::Ready;
  bool         prevScaleOk_ = false;
  uint32_t     settleUntil_ = 0;    // batch-clock ms; weight is ignored until then
  uint32_t     lastSampleT_ = 0;
  float        tempC_       = NAN;  // box air, the last good reading

  // This minute's one-second readings, for its median.
  float   secs_[WEIGHT_SAMPLES];
  uint8_t nSecs_ = 0;

  // The accepted minute values: a ring buffer of the last WEIGHT_TREND_MIN.
  // mins_ is as weighed (temperature-corrected); corr_ is the clamp's total
  // when that minute came in - the decision value uses mins_ + corr_.
  float    mins_[WEIGHT_TREND_MIN];
  float    corr_[WEIGHT_TREND_MIN];
  uint32_t minsT_[WEIGHT_TREND_MIN];
  uint8_t  nMins_ = 0;
  uint8_t  nextMin_ = 0;
  float    lastAccepted_ = NAN;

  // A jump waiting to be believed.
  float    pendingLevel_ = NAN;
  uint8_t  pendingCount_ = 0;
  uint32_t jumpAlertUntil_ = 0;     // batch-clock ms
  bool     jumpAlert_    = false;

  float lossPct_      = NAN;
  bool  byWeight_     = false;
  float noiseG_       = NAN;        // scatter of the last minutes around their trend
  int   reportedTens_ = 0;          // the clamp's total last reported on Serial, in tens of grams
  float integrityPts_ = NAN;
  char  grade_        = '-';

  // The phase's weight goal: on once it has held for WEIGHT_CONFIRM_MS.
  SlowFlag goalReached_{ WEIGHT_CONFIRM_MS, 0 };

  // The end-of-batch zero check.
  StillDetector endStill_;
  uint32_t lastEndSampleMs_ = 0;    // millis(): DONE's batch clock has stopped
  float    endZeroG_        = NAN;
  float    realLossPct_     = NAN;
  char     logNote_[64];
  bool     logNotePending_  = false;

  // Backups (item 11).
  SlowFlag poor_{ WEIGHT_POOR_ON_MS, WEIGHT_POOR_OFF_MS };   // integrity POOR long enough -> time rules
  bool     slowDrying_ = false;   // SLOW_DRYING
  bool     floorNoted_ = false;   // "goal reached, waiting for the time floor" said once this phase

  // The drying curve (item 12): hourly decision weights, oldest first.
  float    hourW_[PLATEAU_WINDOW_H + 1];
  uint32_t hourT_[PLATEAU_WINDOW_H + 1];   // batch-clock ms
  uint8_t  nHours_       = 0;
  uint32_t lastHourT_    = 0;
  float    plateauPct_   = NAN;
  float    plateauTauH_  = NAN;
  float    etaTargetH_   = NAN;
  float    lossPerDay_   = NAN;
  uint8_t  floorUnderTarget_ = 0;   // fits running with the floor under the target...
  uint8_t  floorUnderGoal_   = 0;   // ...and under this phase's goal
  bool     goalHigh_     = false;

  // The NO_WEIGHT alert: drying without usable weight (batch clock).
  SlowFlag noWeight_{ NO_WEIGHT_ON_MS, NO_WEIGHT_OFF_MS };
  void updateNoWeight(bool condition, uint32_t t);
};
