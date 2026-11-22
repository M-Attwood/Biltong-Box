// climate_control.cpp - see climate_control.h for the behaviour.

#include "climate_control.h"
#include "faults.h"

using Phase = Batch::Phase;

void ClimateControl::update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed,
                            uint8_t heaterLimitPct) {
  const Phase phase = batch.phase();

  // The heater's time limits move the PI's ceiling. Without this, the PI would
  // ask for 100 % while only getting 80 %, and its integral would wind up.
  heaterPi_.setOutMax(heaterLimitPct);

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

// Every FAN_STEP_SAMPLES samples (2 min): compare the average RH with the band
// and nudge the fan one step. Then check the warnings on the same averages.
void ClimateControl::runFanBand(const PhaseTargets& t) {
  if (rhAvg_.count() >= FAN_STEP_SAMPLES) {
    const float rh = rhAvg_.mean();
    rhAvg_.clear();
    lastAvgRh_ = rh;

    // Temperature first: more air = more heat carried away. If the heater is
    // already flat out and the air is still too cold, don't speed the fan up
    // for humidity. (Slowing it down is still allowed.)
    const bool tooColdToSpeedUp = heaterPi_.atMax() && lastAvgC_ < t.tempC - FAN_TEMP_PRIORITY_C;

    // int, not uint8_t: "20 - 2" style sums must be allowed to go below the
    // range for a moment, before constrain() pulls them back in.
    int next = dryFanPct_;
    const char* why = "in the band: hold";
    if (rh > t.rhHigh) {
      if (tooColdToSpeedUp) why = "too damp, but held: heater maxed and air too cold";
      else                { next += FAN_STEP_PCT; why = "too damp: up"; }
    } else if (rh < t.rhLow) {
      next -= FAN_STEP_PCT;
      why = "too dry: down";
    }
    dryFanPct_ = constrain(next, t.fanMinPct, t.fanMaxPct);

    if (debug_) {
      Serial.printf("Fan: avg %.1f %%RH (band %.0f-%.0f) -> %s -> %u %%\n",
                    rh, t.rhLow, t.rhHigh, why, dryFanPct_);
    }
    checkWarnings(t);
  }

  // Keep the fan inside the phase's range (e.g. after taking over from a manual 0 %).
  dryFanPct_ = constrain(dryFanPct_, t.fanMinPct, t.fanMaxPct);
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
