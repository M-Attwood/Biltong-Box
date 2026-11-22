// progress.cpp - see progress.h for the rules.

#include "progress.h"
#include <algorithm>   // std::nth_element, for medians
#include "recipe.h"
#include "warnings.h"

using Phase = Batch::Phase;

namespace {
constexpr uint32_t HOUR_MS         = 60UL * 60UL * 1000UL;
constexpr uint32_t MINUTE_MS       = 60UL * 1000UL;
constexpr uint8_t  NO_WEIGHT_INDEX = 5;   // WARN_NO_WEIGHT = bit 5 -> its name/text in warnings.h
constexpr uint8_t  JUMP_INDEX      = 6;   // WARN_WEIGHT_JUMP = bit 6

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

// The median of n values: the middle one once they're in order. Works on a
// copy, so the caller's array isn't shuffled. std::nth_element puts the middle
// value in place without sorting the rest - quicker than a full sort.
float median(const float* values, uint8_t n) {
  if (n == 0) return NAN;
  float tmp[WEIGHT_SAMPLES];                  // big enough for either buffer
  for (uint8_t i = 0; i < n; i++) tmp[i] = values[i];
  std::nth_element(tmp, tmp + n / 2, tmp + n);
  return tmp[n / 2];
}
}  // namespace

void Progress::update(Batch& batch, const Scale& scale, float tempC) {
  if (!isnan(tempC)) tempC_ = tempC;          // keep the last good one through a sensor hiccup
  const Phase shown = batch.displayPhase();   // the drying phase, even under PAUSED / FAULT
  if (shown == Phase::Done) {                 // finished: keep the final numbers on show,
    noWeight_.reset();                        // but the "finishing on time" alert is over
    jumpAlert_ = false;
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
  // (The accepted minutes are kept: they were good. Only this minute is dropped.)
  if (phase != prevPhase_ || (scaleOk && !prevScaleOk_)) {
    settleUntil_ = t + WEIGHT_SETTLE_MS;
    nSecs_ = 0;
    goalReached_.reset();
  }
  prevPhase_   = phase;
  prevScaleOk_ = scaleOk;

  // PAUSED or FAULT: everything stays frozen (so does the phase clock).
  if (!Batch::isDrying(phase)) return;

  // Weight rules need a start weight AND a working, calibrated scale. Otherwise: time.
  const bool scaleUsable = scaleOk && scale.calibrated();
  byWeight_ = !isnan(batch.startWeightG()) && scaleUsable;

  // NO_WEIGHT: this batch is running on time (the start flow had no usable
  // scale, or the scale has gone missing since).
  updateNoWeight(!byWeight_, t);
  jumpAlert_ = t < jumpAlertUntil_;

  takeWeightSample(batch, scale, t);
  checkPhaseEnd(batch);
}

void Progress::updateNoWeight(bool condition, uint32_t t) {
  if (!noWeight_.update(condition, t)) return;   // no change
  if (noWeight_.on()) Serial.printf("WARNING: %s - %s\n", WARN_NAME[NO_WEIGHT_INDEX], WARN_TEXT[NO_WEIGHT_INDEX]);
  else                Serial.printf("Warning over: %s\n", WARN_NAME[NO_WEIGHT_INDEX]);
}

uint16_t Progress::warnings() const {
  uint16_t w = 0;
  if (noWeight_.on()) w |= WARN_NO_WEIGHT;
  if (jumpAlert_)     w |= WARN_WEIGHT_JUMP;
  return w;
}

// A sample every WEIGHT_SAMPLE_MS of batch time; every WEIGHT_SAMPLES of them
// (a minute) becomes one value: their MEDIAN.
void Progress::takeWeightSample(Batch& batch, const Scale& scale, uint32_t t) {
  if (t < settleUntil_) return;                      // still settling
  if (t - lastSampleT_ < WEIGHT_SAMPLE_MS) return;   // not time for the next sample
  lastSampleT_ = t;

  const float raw = scale.grams();   // NAN if missing / not calibrated
  if (isnan(raw)) return;

  // Temperature correction. Warmer than at the start weight -> the scale reads
  // SCALE_TEMP_G_PER_C x dT grams more (it's negative: less), so take that off.
  // Temperature unknown -> no correction.
  const float dT = tempDiffC(batch);
  const float g  = isnan(dT) ? raw : raw - SCALE_TEMP_G_PER_C * dT;

  secs_[nSecs_++] = g;
  if (nSecs_ < WEIGHT_SAMPLES) return;

  const float minuteG = median(secs_, nSecs_);
  nSecs_ = 0;
  onMinuteWeight(batch, minuteG, t);
}

void Progress::onMinuteWeight(Batch& batch, float grams, uint32_t t) {
  const float start = batch.startWeightG();
  if (isnan(start)) return;   // no start weight (the start flow had no usable scale): this batch runs on time

  // Jump check: is this minute a believable step on from the last accepted one?
  const float jumpG = max(WEIGHT_JUMP_G, start * WEIGHT_JUMP_PCT / 100.0f);
  if (isnan(lastAccepted_) || fabsf(grams - lastAccepted_) <= jumpG) {
    pendingCount_ = 0;          // normal: any step that was pending went away again
    accept(grams, t);
  } else {
    // A step bigger than drying can do. Believe it only if it stays put.
    if (pendingCount_ > 0 && fabsf(grams - pendingLevel_) <= jumpG) pendingCount_++;
    else                                                            pendingCount_ = 1;
    pendingLevel_ = grams;
    if (pendingCount_ < WEIGHT_JUMP_CONFIRM_MIN) return;   // not yet: the decisions ignore it

    const float step = grams - lastAccepted_;
    jumpsSq_ += step * step;
    jumpAlertUntil_ = t + WEIGHT_JUMP_ALERT_MS;
    Serial.printf("WARNING: %s - %+.0f g in a minute, and it stayed. %s\n",
                  WARN_NAME[JUMP_INDEX], step, WARN_TEXT[JUMP_INDEX]);
    nMins_ = 0;                 // the old minutes are at the old level: start the trend afresh
    nextMin_ = 0;
    pendingCount_ = 0;
    accept(grams, t);
  }

  // % lost from the decision value: the median of the accepted minutes.
  const float decision = median(mins_, nMins_);
  lossPct_ = (start - decision) / start * 100.0f;
  updateIntegrity(start, tempDiffC(batch));

  // Has this phase's goal been reached? It must stay reached for
  // WEIGHT_CONFIRM_MS before goalReached_ switches on. (A NAN goal - Drying 1 -
  // makes the comparison false, so it never switches on.)
  goalReached_.update(lossPct_ >= phaseGoalPct(batch.phase(), batch.profile()), t);
}

// Add a minute value to the ring buffer of the last WEIGHT_TREND_MIN.
void Progress::accept(float grams, uint32_t t) {
  mins_[nextMin_]  = grams;
  minsT_[nextMin_] = t;
  nextMin_ = (nextMin_ + 1) % WEIGHT_TREND_MIN;
  if (nMins_ < WEIGHT_TREND_MIN) nMins_++;
  lastAccepted_ = grams;
}

float Progress::tempDiffC(const Batch& batch) const {
  return tempC_ - batch.startTempC();   // NAN if either is unknown (NAN - anything = NAN)
}

// Integrity: +- grams from each thing we can measure, combined as the square
// root of the sum of their squares (independent errors add like that), then
// turned into points of % lost.
void Progress::updateIntegrity(float startG, float tempDiffC) {
  // Noise: fit a straight line through the accepted minutes (drying is smooth
  // and slow over 15 minutes), then the RMS of how far they sit off it.
  noiseG_ = NAN;
  if (nMins_ >= 5) {
    // Least squares, with time in minutes from the first value (keeps the numbers small).
    const uint32_t t0 = minsT_[(nextMin_ + WEIGHT_TREND_MIN - nMins_) % WEIGHT_TREND_MIN];
    float sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (uint8_t i = 0; i < nMins_; i++) {
      const float x = (minsT_[i] - t0) / static_cast<float>(MINUTE_MS);
      sx += x; sy += mins_[i]; sxx += x * x; sxy += x * mins_[i];
    }
    const float n     = nMins_;
    const float denom = n * sxx - sx * sx;
    const float slope = denom != 0 ? (n * sxy - sx * sy) / denom : 0.0f;
    const float icpt  = (sy - slope * sx) / n;
    float ss = 0;
    for (uint8_t i = 0; i < nMins_; i++) {
      const float x = (minsT_[i] - t0) / static_cast<float>(MINUTE_MS);
      const float r = mins_[i] - (icpt + slope * x);
      ss += r * r;
    }
    noiseG_ = sqrtf(ss / n);

    // Plausibility: the trend's slope, in % of the start weight per hour.
    // Meat only gets lighter, and no faster than DRY_RATE_MAX_PCT_H. Whatever
    // goes beyond that, for this one minute, is drift the scale made up.
    const float ratePctH = slope * 60.0f / startG * 100.0f;          // slope is g per minute
    float excessPctH = 0.0f;
    if (ratePctH >  DRY_RISE_MAX_PCT_H) excessPctH = ratePctH - DRY_RISE_MAX_PCT_H;   // rising
    if (ratePctH < -DRY_RATE_MAX_PCT_H) excessPctH = -DRY_RATE_MAX_PCT_H - ratePctH;  // impossibly fast
    implausibleG_ += excessPctH / 100.0f * startG / 60.0f;            // that much, over 1 minute, in grams
  }
  if (isnan(noiseG_)) {          // not enough minutes yet to judge
    integrityPts_ = NAN;
    grade_        = '-';
    return;
  }

  const float startTerm = SCALE_STILL_TOL_G / 2.0f;   // the start reading was still to within +-this
  // The temperature correction is only as good as SCALE_TEMP_G_PER_C: +- this many grams.
  const float tempTerm  = isnan(tempDiffC) ? 0.0f : fabsf(tempDiffC) * SCALE_TEMP_UNCERT_G_PER_C;
  const float sumSq     = startTerm * startTerm + noiseG_ * noiseG_ + jumpsSq_ + implausibleG_ * implausibleG_
                        + tempTerm * tempTerm;
  integrityPts_ = sqrtf(sumSq) / startG * 100.0f;
  grade_ = integrityPts_ <= INTEGRITY_GOOD_PT ? 'G' : integrityPts_ <= INTEGRITY_FAIR_PT ? 'F' : 'P';
}

void Progress::checkPhaseEnd(Batch& batch) {
  const uint8_t  p       = profileIndex(batch.profile());
  const uint32_t phaseMs = batch.phaseMs();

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
  prevPhase_      = Phase::Ready;
  prevScaleOk_    = false;
  settleUntil_    = 0;
  lastSampleT_    = 0;
  nSecs_          = 0;
  nMins_          = 0;
  nextMin_        = 0;
  lastAccepted_   = NAN;
  pendingCount_   = 0;
  jumpsSq_        = 0.0f;
  jumpAlertUntil_ = 0;
  jumpAlert_      = false;
  lossPct_        = NAN;
  byWeight_       = false;
  noiseG_         = NAN;
  implausibleG_   = 0.0f;
  integrityPts_   = NAN;
  grade_          = '-';
  goalReached_.reset();
  noWeight_.reset();
}
