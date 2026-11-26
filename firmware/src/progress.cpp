// progress.cpp - see progress.h for the rules.

#include "progress.h"
#include <algorithm>   // std::nth_element, for medians
#include "recipe.h"
#include "settings.h"
#include "warnings.h"

using Phase = Batch::Phase;

namespace {
constexpr uint32_t HOUR_MS         = 60UL * 60UL * 1000UL;
constexpr uint32_t MINUTE_MS       = 60UL * 1000UL;
constexpr uint8_t  NO_WEIGHT_INDEX = 5;   // WARN_NO_WEIGHT = bit 5 -> its name/text in warnings.h
constexpr uint8_t  JUMP_INDEX      = 6;   // WARN_WEIGHT_JUMP = bit 6
constexpr uint8_t  POOR_INDEX      = 7;   // WARN_WEIGHT_POOR = bit 7
constexpr uint8_t  SCALE_DRIFT_INDEX = 8; // WARN_SCALE_DRIFT = bit 8
constexpr uint8_t  SLOW_INDEX      = 9;   // WARN_SLOW_DRYING = bit 9
constexpr uint8_t  GOAL_HIGH_INDEX = 10;  // WARN_GOAL_HIGH = bit 10

// This phase's weight-loss goal, in % of the start weight.
// NAN = this phase isn't ended by weight (Drying 1 is ended by time).
float phaseGoalPct(Phase phase, Profile profile) {
  const float target = profileLoss(profile);   // e.g. 52 % for MEDIUM
  switch (phase) {
    case Phase::Drying2:   return target * live.drying2GoalPct / 100.0f;   // 80 % of it: 41.6 %
    case Phase::Finishing: return target;
    default:               return NAN;
  }
}

// The drying curve: W = floor + amp x exp(-(t - t0) / tau), t in hours.
struct CurveFit {
  bool  ok = false;
  float floorG = NAN, ampG = NAN, tauH = NAN;
};

// For a FIXED tau, the curve is a straight line in x = exp(-(t - t0) / tau):
// W = floor + amp x. So try 40 time constants, fit each line by least squares
// (the same sums as a spreadsheet's trend line), and keep the closest fit.
// A tau at either end of the range means there's no real curve yet.
CurveFit fitCurve(const float* w, const uint32_t* tMs, uint8_t n, float startG) {
  CurveFit best;
  if (n < PLATEAU_MIN_H) return best;
  constexpr uint8_t TAUS = 40;
  constexpr float   TAU_MIN_H = 6.0f, TAU_MAX_H = 240.0f;
  float bestSse = INFINITY;
  for (uint8_t k = 0; k < TAUS; k++) {
    // Evenly spaced on a log scale: 6, 6.6, 7.4 ... 240 h.
    const float tau = TAU_MIN_H * powf(TAU_MAX_H / TAU_MIN_H, k / (TAUS - 1.0f));
    float sx = 0, sy = 0, sxx = 0, sxy = 0;
    for (uint8_t i = 0; i < n; i++) {
      const float x = expf(-((tMs[i] - tMs[0]) / static_cast<float>(HOUR_MS)) / tau);
      sx += x; sy += w[i]; sxx += x * x; sxy += x * w[i];
    }
    const float denom = n * sxx - sx * sx;
    if (denom <= 0.0f) continue;
    const float amp   = (n * sxy - sx * sy) / denom;
    const float floor = (sy - amp * sx) / n;
    float sse = 0;
    for (uint8_t i = 0; i < n; i++) {
      const float x = expf(-((tMs[i] - tMs[0]) / static_cast<float>(HOUR_MS)) / tau);
      const float r = w[i] - (floor + amp * x);
      sse += r * r;
    }
    if (sse < bestSse) {
      bestSse = sse;
      best.floorG = floor; best.ampG = amp; best.tauH = tau;
      best.ok = (k > 0 && k < TAUS - 1);   // at an end of the range: not a real curve
    }
  }
  // Believable? Drying towards a floor (amp > 0), a floor above a fifth of
  // the start and below the weight now, the points close to the curve - and
  // the data covering most of a time constant. (A curve that's barely started
  // to bend says little about where it ends: batch 1's first fits, at 40-48 h,
  // said 62-76 % for a batch heading for ~49 %.)
  const float rms   = sqrtf(bestSse / n);
  const float spanH = (tMs[n - 1] - tMs[0]) / static_cast<float>(HOUR_MS);
  if (!(best.ampG > 0.0f) || best.floorG < 0.2f * startG || best.floorG >= w[n - 1] || rms > 0.005f * startG
      || best.tauH > PLATEAU_TAU_SPAN * spanH) {
    best.ok = false;
  }
  return best;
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
    poor_.reset();
    slowDrying_ = false;
    checkEndZero(batch, scale);               // and weigh the empty rack once it's unloaded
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
  const bool scaleUsable  = scaleOk && scale.calibrated();
  const bool weightUsable = !isnan(batch.startWeightG()) && scaleUsable;
  byWeight_ = weightUsable && !poor_.on();   // weighing POOR for 30 min: time rules until it recovers

  // NO_WEIGHT: this batch is running on time (the start flow had no usable
  // scale, or the scale has gone missing since).
  updateNoWeight(!weightUsable, t);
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
  if (poor_.on())     w |= WARN_WEIGHT_POOR;
  if (slowDrying_)    w |= WARN_SLOW_DRYING;
  if (goalHigh_)      w |= WARN_GOAL_HIGH;
  if (fabsf(endZeroG_) > END_ZERO_WARN_G) w |= WARN_SCALE_DRIFT;   // NAN (not checked): false
  return w;
}

const char* Progress::takeLogNote() {
  if (!logNotePending_) return nullptr;
  logNotePending_ = false;   // handed out once
  return logNote_;
}

// The end-of-batch zero check (progress.h, item 10). Runs in DONE.
void Progress::checkEndZero(const Batch& batch, const Scale& scale) {
  const float start = batch.startWeightG();
  if (isnan(start)) return;                                  // this batch had no weighing
  if (scale.status() != Scale::Status::Ok || !scale.calibrated()) return;

  // Once a second: the reading as the weighing sees it (temperature-corrected).
  const uint32_t now = millis();
  if (now - lastEndSampleMs_ < 1000) return;
  lastEndSampleMs_ = now;
  const float raw = scale.grams();
  if (isnan(raw)) return;
  const float dT = tempDiffC(batch);
  endStill_.add(isnan(dT) ? raw : raw - SCALE_TEMP_G_PER_C * dT, now);
  if (!endStill_.still()) return;                            // swinging, or still being unloaded

  // Emptied? Below a quarter of what the finished meat weighs (the goal's weight).
  const float goalPct = profileLoss(batch.profile());
  const float meatG   = start * (1.0f - goalPct / 100.0f);
  const float emptyG  = endStill_.value() + batch.weighTotals().fallCorrG;   // plus the clamp's grams
  if (emptyG > END_EMPTY_FRAC * meatG) return;               // meat still on
  if (!isnan(endZeroG_) && fabsf(emptyG - endZeroG_) <= SCALE_STILL_TOL_G) return;   // nothing new

  // An empty rack should read 0. Whatever it reads, the finished meat was read
  // that much heavier too - so the real loss is that much bigger.
  endZeroG_    = emptyG;
  realLossPct_ = isnan(lossPct_) ? NAN : lossPct_ + emptyG / start * 100.0f;
  const bool drift = fabsf(emptyG) > END_ZERO_WARN_G;

  Serial.printf("Zero check: the empty rack reads %+.1f g (as the weighing saw it) - %s\n",
                emptyG, drift ? "too far off" : "OK");
  if (!isnan(realLossPct_))
    Serial.printf("Zero check: so the real loss was %.1f %% (shown %.1f %%)\n", realLossPct_, lossPct_);
  if (drift)
    Serial.printf("WARNING: %s - %s\n", WARN_NAME[SCALE_DRIFT_INDEX], WARN_TEXT[SCALE_DRIFT_INDEX]);

  // No commas in a log note: a comma would start a new cell.
  if (isnan(realLossPct_)) snprintf(logNote_, sizeof(logNote_), "zero_check %+.1fg", emptyG);
  else snprintf(logNote_, sizeof(logNote_), "zero_check %+.1fg real_loss %.1f%%", emptyG, realLossPct_);
  logNotePending_ = true;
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
    if (fabsf(step) >= MEAT_STEP_G) {
      meatStep(batch, lastAccepted_, grams);   // meat taken off or hung on: not an error
    } else {
      batch.weighTotals().jumpsSq += step * step;
      jumpAlertUntil_ = t + WEIGHT_JUMP_ALERT_MS;
      Serial.printf("WARNING: %s - %+.0f g in a minute, and it stayed. %s\n",
                    WARN_NAME[JUMP_INDEX], step, WARN_TEXT[JUMP_INDEX]);
    }
    nMins_ = 0;                 // the old minutes are at the old level: start the trend afresh
    nextMin_ = 0;
    pendingCount_ = 0;
    accept(grams, t);
  }

  // The trend: noise, drift, and the clamp. Then note the clamp's total
  // against this new minute (the newest slot is the one before nextMin_).
  updateTrend(batch, batch.startWeightG());
  corr_[(nextMin_ + WEIGHT_TREND_MIN - 1) % WEIGHT_TREND_MIN] = batch.weighTotals().fallCorrG;

  // % lost from the decision value: the median of the accepted minutes, each
  // with the clamp's correction added back. (Read start again: a meat step
  // above may have just changed it.)
  float corrected[WEIGHT_TREND_MIN];
  for (uint8_t i = 0; i < nMins_; i++) corrected[i] = mins_[i] + corr_[i];
  const float decision = median(corrected, nMins_);
  lossPct_ = (batch.startWeightG() - decision) / batch.startWeightG() * 100.0f;
  updateIntegrity(batch, batch.startWeightG(), tempDiffC(batch));

  // Backup: integrity POOR for WEIGHT_POOR_ON_MS -> time rules (update() makes
  // byWeight_ false); GOOD or FAIR for WEIGHT_POOR_OFF_MS -> weight rules again.
  if (poor_.update(grade_ == 'P', t)) {
    if (poor_.on()) Serial.printf("WARNING: %s - %s\n", WARN_NAME[POOR_INDEX], WARN_TEXT[POOR_INDEX]);
    else            Serial.printf("Warning over: %s - weight rules again\n", WARN_NAME[POOR_INDEX]);
  }

  // Has this phase's goal been reached? It must stay reached for
  // WEIGHT_CONFIRM_MS before goalReached_ switches on, and only counts while
  // the weighing is trusted (GOOD or FAIR - not POOR, not '-' not yet known).
  // (A NAN goal - Drying 1 - makes the comparison false, so it never switches on.)
  const bool trusted = grade_ == 'G' || grade_ == 'F';
  goalReached_.update(trusted && lossPct_ >= phaseGoalPct(batch.phase(), batch.profile()), t);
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

// The trend of the accepted minutes: a straight line through them (drying is
// smooth and slow over 15 minutes). From it come the noise (how far the
// minutes sit off the line) and any drift the meat can't have done.
void Progress::updateTrend(Batch& batch, float startG) {
  noiseG_ = NAN;
  if (nMins_ < 5) return;   // not enough minutes yet to judge

  // Least squares, with time in minutes from the first value (keeps the numbers small).
  const uint32_t t0 = minsT_[(nextMin_ + WEIGHT_TREND_MIN - nMins_) % WEIGHT_TREND_MIN];
  float sx = 0, sy = 0, sxx = 0, sxy = 0;
  for (uint8_t i = 0; i < nMins_; i++) {
    const float x = (minsT_[i] - t0) / static_cast<float>(MINUTE_MS);
    sx += x; sy += mins_[i]; sxx += x * x; sxy += x * mins_[i];
  }
  const float n     = nMins_;
  const float denom = n * sxx - sx * sx;
  if (denom <= 0.0f) return;                           // can't happen with different times; just in case
  const float slope = (n * sxy - sx * sy) / denom;     // grams per minute
  const float icpt  = (sy - slope * sx) / n;
  float ss = 0;
  for (uint8_t i = 0; i < nMins_; i++) {
    const float x = (minsT_[i] - t0) / static_cast<float>(MINUTE_MS);
    const float r = mins_[i] - (icpt + slope * x);
    ss += r * r;
  }
  noiseG_ = sqrtf(ss / n);

  // How sure is that slope? Its standard error: the scatter, divided by how
  // spread out in time the minutes are. A wobbly reading = an unsure slope.
  const float slopeSE = sqrtf(ss / (n - 2.0f)) / sqrtf(denom / n);

  // Plausibility, in % of the start weight per hour. Meat only gets lighter,
  // and no faster than DRY_RATE_MAX_PCT_H. Beyond that - by more than
  // DRIFT_SURE_SE standard errors, so a wobble doesn't count - is drift the
  // scale made up.
  const float toPctH   = 60.0f / startG * 100.0f;      // grams per minute -> % per hour
  const float ratePctH = slope * toPctH;
  const float margin   = DRIFT_SURE_SE * slopeSE * toPctH;
  float excessPctH = 0.0f;                             // + rising, - falling too fast
  if (ratePctH >   DRY_RISE_MAX_PCT_H + margin)  excessPctH = ratePctH - (DRY_RISE_MAX_PCT_H + margin);
  if (ratePctH < -(DRY_RATE_MAX_PCT_H + margin)) excessPctH = ratePctH + (DRY_RATE_MAX_PCT_H + margin);
  const float excessG = excessPctH / toPctH;           // over this one minute, in grams

  Batch::WeighTotals& totals = batch.weighTotals();    // & = work on the batch's own copy
  totals.implausibleG += fabsf(excessG);               // integrity counts all of it
  if (excessG < 0.0f) totals.fallCorrG -= excessG;     // the clamp: an impossible fall is added back

  // Say so on Serial every time another 10 g has been added back.
  const int tens = static_cast<int>(totals.fallCorrG / 10.0f);
  if (tens > reportedTens_) {
    reportedTens_ = tens;
    Serial.printf("Weighing: the scale is falling faster than meat can dry - %.0f g added back so far\n",
                  totals.fallCorrG);
  }
}

// Integrity: +- grams from each thing we can measure, combined as the square
// root of the sum of their squares (independent errors add like that), then
// turned into points of % lost.
void Progress::updateIntegrity(const Batch& batch, float startG, float tempDiffC) {
  if (isnan(noiseG_)) {          // not enough minutes yet to judge
    integrityPts_ = NAN;
    grade_        = '-';
    return;
  }

  const Batch::WeighTotals& totals = batch.weighTotals();
  const float startTerm = totals.startUncG;           // how sure the start weight was (+- g)
  // The temperature correction is only as good as SCALE_TEMP_G_PER_C: +- this many grams.
  const float tempTerm  = isnan(tempDiffC) ? 0.0f : fabsf(tempDiffC) * SCALE_TEMP_UNCERT_G_PER_C;
  const float sumSq     = startTerm * startTerm + noiseG_ * noiseG_ + totals.jumpsSq
                        + totals.implausibleG * totals.implausibleG + tempTerm * tempTerm;
  integrityPts_ = sqrtf(sumSq) / startG * 100.0f;
  grade_ = integrityPts_ <= INTEGRITY_GOOD_PT ? 'G' : integrityPts_ <= INTEGRITY_FAIR_PT ? 'F' : 'P';
}

void Progress::checkPhaseEnd(Batch& batch) {
  const Phase    phase   = batch.phase();
  const uint8_t  p       = profileIndex(batch.profile());
  const uint32_t phaseMs = batch.phaseMs();

  if (phase == Phase::Drying1) {   // surface drying: always by time
    if (phaseMs >= static_cast<uint32_t>(live.drying1Hours * HOUR_MS)) moveOn(batch, "surface-drying time is up");
    return;
  }
  if (phase != Phase::Drying2 && phase != Phase::Finishing) return;

  // This phase's timed hours (how long it runs without weight), and from
  // them the time floor and the "slow" mark.
  const uint32_t timedMs = (phase == Phase::Drying2 ? NO_SCALE_DRYING2_HOURS[p]
                                                    : NO_SCALE_FINISHING_HOURS[p]) * HOUR_MS;
  const uint32_t floorMs = timedMs / 100 * WEIGHT_FLOOR_PCT;   // e.g. half of 66 h = 33 h
  const uint32_t slowMs  = timedMs / 100 * SLOW_DRYING_PCT;    // e.g. 1.5 x 66 h = 99 h

  // Time rules: no usable weight, or the weighing has been POOR for 30 min.
  if (!byWeight_) {
    slowDrying_ = false;
    if (phaseMs >= timedMs) moveOn(batch, poor_.on() ? "time is up (weighing POOR)" : "time is up (no weight)");
    return;
  }

  // The drying curve: a new point every hour (item 12).
  hourlyCurve(batch, batch.batchMs());

  // Weight rules: the goal, held for 30 min - but never before the time floor.
  if (goalReached_.on()) {
    if (phaseMs >= floorMs) {
      moveOn(batch, phase == Phase::Drying2 ? "80 % of the goal lost" : "goal lost - DONE");
      return;
    }
    if (!floorNoted_) {   // say once why it's waiting
      floorNoted_ = true;
      Serial.printf("Progress: goal reached, but %s runs at least %.0f h (time floor) - %.1f h to go\n",
                    Batch::phaseName(phase), floorMs / 3600000.0, (floorMs - phaseMs) / 3600000.0);
    }
  }

  // Out of reach in this air, and drying has stalled: finish here rather than
  // run for days. (Never on the forecast alone - the last 24 h must agree.)
  if (!goalReached_.on() && phaseMs >= floorMs && stalled(batch)) {
    char why[96];
    snprintf(why, sizeof(why), "drying has stalled at %.1f %% (heading for %.1f %% in this air, under the goal)",
             lossPct_, plateauPct_);
    moveOn(batch, why);
    return;
  }

  // SLOW_DRYING: still short of the goal well past the timed hours. It keeps
  // drying (the meat may just be thick) - the warning asks for a look.
  const bool slow = !goalReached_.on() && phaseMs >= slowMs;
  if (slow != slowDrying_) {
    if (slow) Serial.printf("WARNING: %s - %s\n", WARN_NAME[SLOW_INDEX], WARN_TEXT[SLOW_INDEX]);
    else      Serial.printf("Warning over: %s\n", WARN_NAME[SLOW_INDEX]);
  }
  slowDrying_ = slow;
}

void Progress::moveOn(Batch& batch, const char* why) {
  Serial.printf("Progress: %s finished - %s", Batch::phaseName(batch.phase()), why);
  if (!isnan(lossPct_)) Serial.printf(" (%.1f %% lost so far)", lossPct_);
  Serial.println();
  batch.advance();
  goalReached_.reset();
  floorNoted_  = false;
  slowDrying_  = false;
  floorUnderGoal_ = 0;   // a new phase, a new goal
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
  jumpAlertUntil_ = 0;
  jumpAlert_      = false;
  lossPct_        = NAN;
  byWeight_       = false;
  noiseG_         = NAN;
  reportedTens_   = 0;
  poor_.reset();
  slowDrying_     = false;
  floorNoted_     = false;
  endStill_.reset();
  lastEndSampleMs_ = 0;
  endZeroG_       = NAN;
  realLossPct_    = NAN;
  logNotePending_ = false;
  integrityPts_   = NAN;
  grade_          = '-';
  goalReached_.reset();
  noWeight_.reset();
  nHours_           = 0;
  lastHourT_        = 0;
  plateauPct_       = NAN;
  plateauTauH_      = NAN;
  etaTargetH_       = NAN;
  lossPerDay_       = NAN;
  floorUnderTarget_ = 0;
  floorUnderGoal_   = 0;
  goalHigh_         = false;
}

// Meat taken off or hung on (item 3). before / after: the accepted minute
// weights either side of the step.
void Progress::meatStep(Batch& batch, float before, float after) {
  const float start = batch.startWeightG();
  float newStart;
  if (after < before) {
    // Taken off. What's left has dried like the rest, so it lost the same
    // share: scale the start weight by the same after/before. "% lost" then
    // carries on unchanged, for the meat still hanging.
    const float ratio = after / before;
    newStart = start * ratio;
    batch.weighTotals().startUncG *= ratio;
    for (uint8_t i = 0; i < nHours_; i++) hourW_[i] *= ratio;   // the curve, in the same terms
    snprintf(logNote_, sizeof(logNote_), "meat_off %+.0fg start_now %.0fg", after - before, newStart);
  } else {
    // Hung on. It's fresh: its weight is simply more start weight. The curve
    // starts again - the new meat dries on its own clock.
    newStart = start + (after - before);
    nHours_  = 0;
    snprintf(logNote_, sizeof(logNote_), "meat_on %+.0fg start_now %.0fg", after - before, newStart);
  }
  batch.setStartWeight(newStart, batch.startTempC());
  logNotePending_ = true;
  Serial.printf("Weighing: %+.0f g in a minute and it stayed - meat %s. Start weight now %.0f g, "
                "so %% lost carries on for what's hanging.\n",
                after - before, after < before ? "taken off" : "hung on", newStart);
}

// Once an hour of batch time (Drying 2 and Finishing, trusted weighing only):
// keep the decision weight, refit the curve, and update the forecast.
void Progress::hourlyCurve(const Batch& batch, uint32_t t) {
  const Phase phase = batch.phase();
  if (phase != Phase::Drying2 && phase != Phase::Finishing) return;
  if (isnan(lossPct_) || !(grade_ == 'G' || grade_ == 'F')) return;
  if (nHours_ > 0 && t - lastHourT_ < HOUR_MS) return;
  lastHourT_ = t;

  const float start = batch.startWeightG();
  if (nHours_ == PLATEAU_WINDOW_H + 1) {              // full: drop the oldest
    memmove(hourW_, hourW_ + 1, PLATEAU_WINDOW_H * sizeof(float));
    memmove(hourT_, hourT_ + 1, PLATEAU_WINDOW_H * sizeof(uint32_t));
    nHours_--;
  }
  hourW_[nHours_] = start * (1.0f - lossPct_ / 100.0f);
  hourT_[nHours_] = t;
  nHours_++;

  // Points lost in the last 24 h (from the point ~24 h back, if there is one).
  lossPerDay_ = NAN;
  for (uint8_t i = 0; i < nHours_; i++) {
    if (t - hourT_[i] <= 24UL * HOUR_MS) {
      if (t - hourT_[i] >= 23UL * HOUR_MS) lossPerDay_ = (hourW_[i] - hourW_[nHours_ - 1]) / start * 100.0f;
      break;
    }
  }

  const CurveFit fit = fitCurve(hourW_, hourT_, nHours_, start);
  if (!fit.ok) {
    plateauPct_ = plateauTauH_ = etaTargetH_ = NAN;
    floorUnderTarget_ = floorUnderGoal_ = 0;
    return;
  }
  plateauPct_  = (1.0f - fit.floorG / start) * 100.0f;
  plateauTauH_ = fit.tauH;

  // When does it reach the target? Solve floor + (W_now - floor) e^(-h/tau) = W_target.
  const float target  = profileLoss(batch.profile());
  const float wNow    = hourW_[nHours_ - 1];
  const float wTarget = start * (1.0f - target / 100.0f);
  if (wNow <= wTarget)          etaTargetH_ = 0.0f;
  else if (wTarget > fit.floorG) etaTargetH_ = fit.tauH * logf((wNow - fit.floorG) / (wTarget - fit.floorG));
  else                          etaTargetH_ = NAN;   // under the floor: not in this air

  // Out of reach? Counted in fits running, so one odd fit doesn't decide it.
  const float goal = phaseGoalPct(phase, batch.profile());
  floorUnderTarget_ = plateauPct_ < target - PLATEAU_MARGIN_PT ? min(floorUnderTarget_ + 1, 255) : 0;
  floorUnderGoal_   = plateauPct_ < goal   - PLATEAU_MARGIN_PT ? min(floorUnderGoal_ + 1, 255)   : 0;
  const bool high = floorUnderTarget_ >= PLATEAU_CONFIRM_FITS || (goalHigh_ && plateauPct_ < target - 0.5f);
  if (high != goalHigh_) {
    if (high) Serial.printf("NOTICE: %s - heading for %.1f %%, the target is %.0f %%. %s\n",
                            WARN_NAME[GOAL_HIGH_INDEX], plateauPct_, target, WARN_TEXT[GOAL_HIGH_INDEX]);
    else      Serial.printf("NOTICE over: %s - now heading for %.1f %%\n", WARN_NAME[GOAL_HIGH_INDEX], plateauPct_);
  }
  goalHigh_ = high;
  Serial.printf("Curve: heading for %.1f %% lost (tau %.0f h), %.1f points in the last 24 h%s\n",
                plateauPct_, plateauTauH_, lossPerDay_, isnan(etaTargetH_) ? "" : "");
}

// This phase's goal is out of reach in this air (several fits agree), and the
// last 24 h agree: the meat is barely losing any more.
bool Progress::stalled(const Batch& batch) const {
  (void)batch;
  if (live.stallPtsPerDay <= 0.0f) return false;           // switched off
  if (floorUnderGoal_ < PLATEAU_CONFIRM_FITS) return false;
  return !isnan(lossPerDay_) && lossPerDay_ < live.stallPtsPerDay;
}
