// progress.cpp - see progress.h for the rules.

#include "progress.h"
#include "recipe.h"
#include "warnings.h"

using Phase = Batch::Phase;

namespace {
constexpr uint32_t HOUR_MS        = 60UL * 60UL * 1000UL;
constexpr uint8_t  NO_WEIGHT_INDEX = 5;   // WARN_NO_WEIGHT = bit 5 -> its name/text in warnings.h

// This phase's weight-loss goal, in % of the start weight.
// NAN = this phase isn't ended by weight (Drying 1 is ended by time).
float phaseGoalPct(Phase phase, Profile profile) {
  const float target = PROFILE_LOSS[profileIndex(profile)];   // e.g. 52 % for MEDIUM
  switch (phase) {
    case Phase::Drying2:   return target * DRYING2_GOAL_PCT / 100.0f;   // 80 % of it: 41.6 %
    case Phase::Finishing: return target;
    default:               return NAN;
  }
}
}  // namespace

void Progress::update(Batch& batch, const Scale& scale) {
  const Phase shown = batch.displayPhase();   // the drying phase, even under PAUSED / FAULT
  if (shown == Phase::Done) {                 // finished: keep the final numbers on show,
    noWeight_.reset();                        // but the "finishing on time" alert is over
    return;
  }
  if (!Batch::isDrying(shown)) {              // READY: no batch
    reset();
    return;
  }

  const Phase    phase   = batch.phase();
  const uint32_t t       = batch.batchMs();   // the batch clock (sped up by 's' on the bench)
  const bool     scaleOk = scale.status() == Scale::Status::Ok;

  // Settle. Any phase change (START, pause/resume, fault/clear, moving on, and
  // the first call after a reboot, because prevPhase_ starts as READY) or the
  // scale coming back: the rack may be swinging, so ignore the weight for a bit.
  if (phase != prevPhase_ || (scaleOk && !prevScaleOk_)) {
    settleUntil_ = t + WEIGHT_SETTLE_MS;
    minuteAvg_.clear();
    goalReached_.reset();
  }
  prevPhase_   = phase;
  prevScaleOk_ = scaleOk;

  // PAUSED or FAULT: everything stays frozen (so does the phase clock).
  if (!Batch::isDrying(phase)) return;

  // Weight rules need a start weight AND a working, calibrated scale. Otherwise: time.
  const bool scaleUsable = scaleOk && scale.calibrated();
  byWeight_ = !isnan(batch.startWeightG()) && scaleUsable;

  // NO_WEIGHT: running on time. But not while we're still (normally) waiting
  // for the start weight, early in the batch, with a working scale.
  const bool stillWaiting = isnan(batch.startWeightG()) && scaleUsable && t <= START_WEIGHT_WINDOW_MS;
  updateNoWeight(!byWeight_ && !stillWaiting, t);

  takeWeightSample(batch, scale, t);
  checkPhaseEnd(batch);
}

void Progress::updateNoWeight(bool condition, uint32_t t) {
  if (!noWeight_.update(condition, t)) return;   // no change
  if (noWeight_.on()) Serial.printf("WARNING: %s - %s\n", WARN_NAME[NO_WEIGHT_INDEX], WARN_TEXT[NO_WEIGHT_INDEX]);
  else                Serial.printf("Warning over: %s\n", WARN_NAME[NO_WEIGHT_INDEX]);
}

uint8_t Progress::warnings() const {
  return noWeight_.on() ? WARN_NO_WEIGHT : 0;
}

// A sample every WEIGHT_SAMPLE_MS of batch time; every WEIGHT_SAMPLES of them
// (a minute) becomes one averaged weight.
void Progress::takeWeightSample(Batch& batch, const Scale& scale, uint32_t t) {
  if (t < settleUntil_) return;                      // still settling
  if (t - lastSampleT_ < WEIGHT_SAMPLE_MS) return;   // not time for the next sample
  lastSampleT_ = t;

  const float g = scale.grams();   // NAN if missing / not calibrated
  if (isnan(g)) return;

  minuteAvg_.add(g);
  if (minuteAvg_.count() < WEIGHT_SAMPLES) return;

  const float minuteG = minuteAvg_.mean();
  minuteAvg_.clear();
  onMinuteWeight(batch, minuteG, t);
}

void Progress::onMinuteWeight(Batch& batch, float grams, uint32_t t) {
  const float start = batch.startWeightG();

  // No start weight yet: early in the batch, this minute's average becomes it.
  if (isnan(start)) {
    if (t > START_WEIGHT_WINDOW_MS) return;   // too late: this batch runs on time
    if (grams < START_WEIGHT_MIN_G) {
      if (!toldEmptyRack_) {
        toldEmptyRack_ = true;
        Serial.printf("Progress: the rack reads %.0f g - empty, or not zeroed? Still waiting for a start weight\n", grams);
      }
      return;
    }
    batch.setStartWeight(grams);   // BatchStore sees the change and saves it straight away
    const float goal = PROFILE_LOSS[profileIndex(batch.profile())];
    Serial.printf("Progress: start weight %.0f g. Goal %.0f %% lost = done at about %.0f g\n",
                  grams, goal, grams * (1.0f - goal / 100.0f));
    return;
  }

  lossPct_ = (start - grams) / start * 100.0f;

  // Has this phase's goal been reached? It must stay reached for
  // WEIGHT_CONFIRM_MS before goalReached_ switches on. (A NAN goal - Drying 1 -
  // makes the comparison false, so it never switches on.)
  goalReached_.update(lossPct_ >= phaseGoalPct(batch.phase(), batch.profile()), t);
}

void Progress::checkPhaseEnd(Batch& batch) {
  const uint8_t  p       = profileIndex(batch.profile());
  const uint32_t phaseMs = batch.phaseMs();

  if (isnan(batch.startWeightG()) && batch.batchMs() > START_WEIGHT_WINDOW_MS && !toldNoStartWeight_) {
    toldNoStartWeight_ = true;
    Serial.println("Progress: no start weight in the first hour - this batch will finish on TIME");
  }

  switch (batch.phase()) {
    case Phase::Drying1:
      if (phaseMs >= DRYING1_HOURS * HOUR_MS) moveOn(batch, "surface-drying time is up");
      break;

    case Phase::Drying2:
      if (byWeight_) {
        if (goalReached_.on()) moveOn(batch, "80 % of the goal lost");
      } else if (phaseMs >= NO_SCALE_DRYING2_HOURS[p] * HOUR_MS) {
        moveOn(batch, "time is up (no weight)");
      }
      break;

    case Phase::Finishing:
      if (byWeight_) {
        if (goalReached_.on()) moveOn(batch, "goal lost - DONE");
      } else if (phaseMs >= NO_SCALE_FINISHING_HOURS[p] * HOUR_MS) {
        moveOn(batch, "time is up (no weight)");
      }
      break;

    default:
      break;
  }
}

void Progress::moveOn(Batch& batch, const char* why) {
  Serial.printf("Progress: %s finished - %s", Batch::phaseName(batch.phase()), why);
  if (!isnan(lossPct_)) Serial.printf(" (%.1f %% lost so far)", lossPct_);
  Serial.println();
  batch.advance();
  goalReached_.reset();
}

void Progress::reset() {
  prevPhase_         = Phase::Ready;
  prevScaleOk_       = false;
  settleUntil_       = 0;
  lastSampleT_       = 0;
  minuteAvg_.clear();
  lossPct_           = NAN;
  byWeight_          = false;
  toldNoStartWeight_ = false;
  toldEmptyRack_     = false;
  goalReached_.reset();
  noWeight_.reset();
}
