// climate_control.cpp - see climate_control.h for the behaviour.

#include "climate_control.h"
#include "faults.h"
#include "settings.h"

using Phase = Batch::Phase;

void ClimateControl::update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed,
                            uint8_t heaterLimitPct) {
  const Phase phase = batch.phase();

  // The heater's time limits move the PI's ceiling. Without this, the PI would
  // ask for 100 % while only getting 80 %, and its integral would wind up.
  heaterPi_.setOutMax(heaterLimitPct);

  // The gains can be changed on the Under the hood page (bumpless, see setTuning).
  heaterPi_.setTuning(live.heaterKp, live.heaterTiMin * 60.0f);

  // Drying: the recipe steers both outputs.
  if (Batch::isDrying(phase)) {
    runDrying(phase, climate, heaterAllowed);
    return;
  }

  // Every other state: no heat, and a fixed fan speed.
  heaterPct_ = 0;
  targets_   = nullptr;
  tempAvg_.clear();   // samples from before a pause/fault are stale by the time it carries on
  rhAvg_.clear();
  switch (phase) {
    case Phase::Paused: fanPct_ = FAN_PAUSED_PCT;                  break;
    case Phase::Fault:  fanPct_ = faultFanPct(batch.faultCode());  break;
    case Phase::Done:   fanPct_ = FAN_DONE_PCT;                    break;
    default:            fanPct_ = 0;                               break;   // READY
  }

  // The batch is over (READY or DONE): forget the drying settings and warnings,
  // so the next batch starts fresh. PAUSED and FAULT keep them.
  if (phase == Phase::Ready || phase == Phase::Done) {
    lastDrying_ = Phase::Ready;
    clearWarnings();
  }
}

void ClimateControl::runDrying(Phase phase, const ClimateSensor& climate, bool heaterAllowed) {
  const PhaseTargets* t = targetsFor(phase);   // never nullptr here: phase is a drying phase

  // A new drying phase (or the first one): start the fan at that phase's value.
  if (phase != lastDrying_) {
    // A brand-new batch starts with no heat "learned" yet. Later phase changes
    // keep the PI's integral: it's the box's heat loss, still about right.
    if (lastDrying_ == Phase::Ready) heaterPi_.startFrom(0.0f);
    lastDrying_ = phase;
    dryFanPct_  = t->fanStartPct;              // -> = "the member of the struct this pointer points to"
    resetFanController();                      // a new phase, a new band: start the fan's memory afresh
    Serial.printf("Control: %s - aim %.1f C, %.0f-%.0f %%RH, fan %u-%u %%\n",
                  Batch::phaseName(phase), t->tempC, t->rhLow, t->rhHigh, t->fanMinPct, t->fanMaxPct);
  }
  targets_ = t;

  // One sample a second (only good readings count).
  const uint32_t now = millis();
  if (now - lastSampleMs_ >= CONTROL_SAMPLE_MS) {
    lastSampleMs_ = now;
    if (climate.ok()) {
      tempAvg_.add(climate.temperatureC());
      rhAvg_.add(climate.humidity());
    }
  }

  runHeaterPi(*t, heaterAllowed);              // *t = "the struct t points to"
  runFanBand(*t);
}

// Every HEATER_PI_SAMPLES samples (10 s): one PI step on their average.
void ClimateControl::runHeaterPi(const PhaseTargets& t, bool heaterAllowed) {
  if (tempAvg_.count() >= HEATER_PI_SAMPLES) {
    const float avgC = tempAvg_.mean();
    const float dtS  = HEATER_PI_SAMPLES * CONTROL_SAMPLE_MS / 1000.0f;   // 10 s
    tempAvg_.clear();
    lastAvgC_ = avgC;

    // heaterAllowed = false (an interlock is blocking the heat, e.g. the fan
    // is still spinning up): the box isn't getting our heat, so don't let the
    // integral "learn" from it.
    heaterPi_.update(t.tempC, avgC, dtS, heaterAllowed);

    if (debug_) {
      Serial.printf("PI: aim %.1f  avg %.2f C  error %+.2f  ->  P %+.1f + I %.1f = %.1f %%%s%s\n",
                    t.tempC, avgC, t.tempC - avgC, heaterPi_.pTerm(), heaterPi_.iTerm(),
                    heaterPi_.output(), heaterPi_.atMax() ? "  (at the limit)" : "",
                    heaterAllowed ? "" : "  (heater blocked: I frozen)");
    }
  }

  // Between steps, keep using the last answer. lroundf() rounds to the nearest whole %.
  heaterPct_ = static_cast<uint8_t>(lroundf(heaterPi_.output()));
}

// The fan's humidity controller (v1.1.0). Every live.fanPeriodS (2 min), one
// decision on the average humidity AND its trend - how far it moved since the
// decision before:
//
//   above the band  up. Still climbing after a step up? That step wasn't
//                   enough, so the next one doubles (2 -> 4 -> 8 -> 16 %).
//                   It drops back to the smallest step once it stops rising.
//   inside the band hold.
//   below the band  down - doubling too while it keeps falling - and a DRY CAP:
//                   the fan can't go above where it ended up until the
//                   humidity is back over the middle of the band. Dry air
//                   moving fast seals the surface (case-hardening); the cap,
//                   not a fixed ceiling, is what stops that.
void ClimateControl::runFanBand(const PhaseTargets& t) {
  const uint16_t samples = static_cast<uint16_t>(max(10L, lroundf(live.fanPeriodS * 1000.0f / CONTROL_SAMPLE_MS)));
  if (rhAvg_.count() >= samples) {
    const float rh = rhAvg_.mean();
    rhAvg_.clear();
    lastAvgRh_ = rh;
    trendRh_   = isnan(prevRh_) ? 0.0f : rh - prevRh_;   // + = climbing since last time
    prevRh_    = rh;

    const int   smallest = lroundf(live.fanStepPct);
    const int   biggest  = lroundf(live.fanStepMaxPct);
    const float middle   = (t.rhLow + t.rhHigh) / 2.0f;
    const bool  rising   = trendRh_ >  FAN_TREND_RH;
    const bool  falling  = trendRh_ < -FAN_TREND_RH;

    // Temperature first: more air = more heat carried away. If the heater is
    // already flat out and the air is still too cold, don't speed the fan up
    // for humidity. (Slowing it down is still allowed.)
    const bool tooColdToSpeedUp = heaterPi_.atMax() && lastAvgC_ < t.tempC - FAN_TEMP_PRIORITY_C;

    // Comfortably back in the band: the dry cap lifts.
    if (dryCapOn_ && rh >= middle) dryCapOn_ = false;

    // int, not uint8_t: "20 - 4" style sums must be allowed to go below the
    // range for a moment, before constrain() pulls them back in.
    int    next = dryFanPct_;
    int8_t move = 0;
    if (rh > t.rhHigh) {
      upStep_   = (lastMove_ > 0 && rising) ? min(upStep_ * 2, biggest) : smallest;
      downStep_ = smallest;
      if (tooColdToSpeedUp) {
        fanWhy_ = "too damp, but held: heater maxed and air too cold";
      } else {
        next += upStep_;
        move  = +1;
        fanWhy_ = upStep_ > smallest ? "too damp and still climbing: up faster" : "too damp: up";
      }
    } else if (rh < t.rhLow) {
      downStep_ = (lastMove_ < 0 && falling) ? min(downStep_ * 2, biggest) : smallest;
      upStep_   = smallest;
      next -= downStep_;
      move  = -1;
      fanWhy_ = downStep_ > smallest ? "too dry and still falling: down faster, capped" : "too dry: down, capped";
    } else {
      upStep_ = downStep_ = smallest;
      fanWhy_ = dryCapOn_ ? "in the band: hold (dry cap on)" : "in the band: hold";
    }

    const int ceiling = dryCapOn_ ? dryCapPct_ : t.fanMaxPct;
    dryFanPct_ = constrain(next, t.fanMinPct, max(ceiling, static_cast<int>(t.fanMinPct)));
    if (move < 0) {                   // too dry: the fan stays at or below here for now
      dryCapOn_  = true;
      dryCapPct_ = dryFanPct_;
    }
    lastMove_ = move;

    if (debug_) {
      Serial.printf("Fan: avg %.1f %%RH (band %.0f-%.0f, trend %+.1f) -> %s -> %u %%%s\n",
                    rh, t.rhLow, t.rhHigh, trendRh_, fanWhy_, dryFanPct_, dryCapOn_ ? " (dry cap)" : "");
    }
    checkWarnings(t);
  }

  // Keep the fan inside the phase's range and under the dry cap (e.g. after
  // taking over from a manual setting, or a setting changed on the web page).
  const int ceiling = dryCapOn_ ? dryCapPct_ : t.fanMaxPct;
  dryFanPct_ = constrain(static_cast<int>(dryFanPct_), static_cast<int>(t.fanMinPct),
                         max(ceiling, static_cast<int>(t.fanMinPct)));
  fanPct_    = dryFanPct_;
}

// "Out of reach": an output is at its limit and the reading STILL isn't where
// it should be. The controllers already stop pushing (anti-windup, fan range);
// this just tells you, so a slow batch has a reason. Comparisons with NAN
// (no average yet) are always false, so nothing is raised before the first data.
void ClimateControl::checkWarnings(const PhaseTargets& t) {
  const bool condition[WARN_CLIMATE_COUNT] = {
    heaterPi_.atMax() && lastAvgC_ < t.tempC - WARN_TEMP_LOW_C,    // TEMP_LOW
    heaterPi_.atMin() && lastAvgC_ > t.tempC + WARN_TEMP_HIGH_C,   // TEMP_HIGH
    dryFanPct_ >= t.fanMaxPct && lastAvgRh_ > t.rhHigh,            // RH_HIGH
    dryFanPct_ <= t.fanMinPct && lastAvgRh_ < t.rhLow,             // RH_LOW
    lastAvgRh_ > WARN_MOULD_RH,                                    // MOULD_RISK
  };

  const uint32_t now = millis();
  for (uint8_t i = 0; i < WARN_CLIMATE_COUNT; i++) {
    if (!warnFlags_[i].update(condition[i], now)) continue;   // no change for this one

    const uint16_t bit = 1 << i;
    if (warnFlags_[i].on()) {
      warnings_ |= bit;                        // switch this bit on
      Serial.printf("WARNING: %s - %s\n", WARN_NAME[i], WARN_TEXT[i]);
    } else {
      warnings_ &= ~bit;                       // ~ flips every bit, so this switches just this one off
      Serial.printf("Warning over: %s\n", WARN_NAME[i]);
    }
  }
}

void ClimateControl::clearWarnings() {
  for (SlowFlag& f : warnFlags_) f.reset();   // "for each flag f in the array"
  warnings_  = 0;
  lastAvgC_  = NAN;
  lastAvgRh_ = NAN;
  resetFanController();
}

void ClimateControl::resetFanController() {
  prevRh_    = NAN;
  trendRh_   = NAN;
  upStep_    = downStep_ = static_cast<uint8_t>(lroundf(live.fanStepPct));
  lastMove_  = 0;
  dryCapOn_  = false;
  dryCapPct_ = 100;
  fanWhy_    = "waiting for the first average";
}

void ClimateControl::takeOverFrom(uint8_t heaterPct, uint8_t fanPct) {
  heaterPi_.startFrom(heaterPct);   // the next PI step carries on from your heater %
  dryFanPct_ = fanPct;              // the fan carries on from where you left it
}

// Which fan speed suits each fault. (The heater is off for every fault.)
uint8_t ClimateControl::faultFanPct(uint8_t faultCode) {
  switch (faultCode) {
    case FAULT_TEMP_SENSOR: return FAN_SENSOR_FAULT_PCT;   // can't see the air: steady breeze
    case FAULT_FAN_STALL:   return FAN_FULL_PCT;           // give it the most drive to restart
    case FAULT_OVER_TEMP:   return FAN_FULL_PCT;           // pull in room air to cool down
    default:                return FAN_SENSOR_FAULT_PCT;   // an unknown fault: play safe, keep air moving
  }
}
