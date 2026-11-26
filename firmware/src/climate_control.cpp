// climate_control.cpp - see climate_control.h for the behaviour.
// tools/climate_sim.py holds a line-for-line copy of decideFan() (Brain12):
// change one, change the other, and run the simulation again.

#include "climate_control.h"
#include "faults.h"
#include "settings.h"

using Phase = Batch::Phase;

float absoluteHumidity(float tempC, float rh) {
  // The most water vapour air can hold rises steeply with temperature
  // (Tetens' formula, in kPa); RH says what share of that is there.
  // 2167 turns kPa of vapour into grams per cubic metre at that temperature.
  const float satKpa = 0.6108f * expf(17.27f * tempC / (tempC + 237.3f));
  return 2167.0f * satKpa * rh / 100.0f / (273.15f + tempC);
}

void ClimateControl::update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed) {
  const Phase phase = batch.phase();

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
  aimC_      = NAN;
  tempAvg_.clear();   // samples from before a pause/fault are stale by the time it carries on
  rhAvg_.clear();
  periodTempAvg_.clear();
  heaterSum_   = 0.0f;
  heaterCount_ = 0;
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
    if (t->tempC > 0.0f) {
      Serial.printf("Control: %s - aim %.1f C, %.0f-%.0f %%RH, fan %u-%u %%\n",
                    Batch::phaseName(phase), t->tempC, t->rhLow, t->rhHigh, t->fanMinPct, t->fanMaxPct);
    } else {
      Serial.printf("Control: %s - no heat, %.0f-%.0f %%RH, fan %u-%u %%\n",
                    Batch::phaseName(phase), t->rhLow, t->rhHigh, t->fanMinPct, t->fanMaxPct);
    }
  }
  targets_ = t;

  // The aim: the recipe's, plus the warm/cool shift - which never takes it
  // outside AIM_SHIFTED_MIN_C..AIM_SHIFTED_MAX_C (the recipe's own value may be,
  // if you set it there). An aim of 0 = this phase doesn't heat at all.
  if (t->tempC > 0.0f) {
    aimC_ = constrain(t->tempC + shiftC_, min(t->tempC, AIM_SHIFTED_MIN_C), max(t->tempC, AIM_SHIFTED_MAX_C));
  } else {
    aimC_ = NAN;
  }

  // One sample a second (only good readings count).
  const uint32_t now = millis();
  if (now - lastSampleMs_ >= CONTROL_SAMPLE_MS) {
    lastSampleMs_ = now;
    if (climate.ok()) {
      tempAvg_.add(climate.temperatureC());
      rhAvg_.add(climate.humidity());
      periodTempAvg_.add(climate.temperatureC());
    }
  }

  runHeaterPi(heaterAllowed);
  // Drying 1 is special twice over: its aim is only a FLOOR (it heats a cold
  // room up to it, and a warmer room is fine - so it never warns "too warm"),
  // and the meat is at its wettest and dripping, so air comes first (decideFan).
  runFan(*t, phase == Phase::Drying1);         // *t = "the struct t points to"
}

// Every HEATER_PI_SAMPLES samples (10 s): one PI step on their average.
void ClimateControl::runHeaterPi(bool heaterAllowed) {
  if (isnan(aimC_)) {                          // this phase doesn't heat
    heaterPi_.startFrom(0.0f);                 // if a later phase does, it starts from cold
    heaterPct_ = 0;
    if (tempAvg_.count() >= HEATER_PI_SAMPLES) {
      lastAvgC_ = tempAvg_.mean();
      tempAvg_.clear();
    }
    return;
  }

  if (tempAvg_.count() >= HEATER_PI_SAMPLES) {
    const float avgC = tempAvg_.mean();
    const float dtS  = HEATER_PI_SAMPLES * CONTROL_SAMPLE_MS / 1000.0f;   // 10 s
    tempAvg_.clear();
    lastAvgC_ = avgC;

    // heaterAllowed = false (an interlock is blocking the heat, e.g. the fan
    // is still spinning up): the box isn't getting our heat, so don't let the
    // integral "learn" from it.
    heaterPi_.update(aimC_, avgC, dtS, heaterAllowed);
    heaterSum_ += heaterPi_.output();          // for the fan: how hard the heater is working
    heaterCount_++;

    if (debug_) {
      Serial.printf("PI: aim %.1f  avg %.2f C  error %+.2f  ->  P %+.1f + I %.1f = %.1f %%%s%s\n",
                    aimC_, avgC, aimC_ - avgC, heaterPi_.pTerm(), heaterPi_.iTerm(),
                    heaterPi_.output(), heaterPi_.atMax() ? "  (flat out)" : "",
                    heaterAllowed ? "" : "  (heater blocked: I frozen)");
    }
  }

  // Between steps, keep using the last answer. lroundf() rounds to the nearest whole %.
  heaterPct_ = static_cast<uint8_t>(lroundf(heaterPi_.output()));
}

// Every live.fanPeriodS (2 min): one decision on that period's averages.
void ClimateControl::runFan(const PhaseTargets& t, bool drying1) {
  const uint16_t samples = static_cast<uint16_t>(max(10L, lroundf(live.fanPeriodS * 1000.0f / CONTROL_SAMPLE_MS)));
  if (rhAvg_.count() >= samples) {
    const float rh    = rhAvg_.mean();
    const float tempC = periodTempAvg_.mean();
    rhAvg_.clear();
    periodTempAvg_.clear();
    heaterAvg_   = heaterCount_ ? heaterSum_ / heaterCount_ : 0.0f;
    heaterSum_   = 0.0f;
    heaterCount_ = 0;
    lastAvgRh_   = rh;
    lastPeriodC_ = tempC;

    decideFan(t, rh, tempC, heaterAvg_, drying1);

    if (debug_) {
      Serial.printf("Fan: avg %.1f %%RH (band %.0f-%.0f, trend %+.1f), %.2f C, heater avg %.0f %% -> %s -> fan %u %%, shift %+.1f C%s%s\n",
                    rh, t.rhLow, t.rhHigh, trendRh_, tempC, heaterAvg_, fanWhy_, dryFanPct_, shiftC_,
                    heatCapOn_ ? " (heat cap)" : "", dryCapOn_ ? " (dry cap)" : "");
    }
    checkWarnings(t, drying1);
  }

  // Keep the fan inside the phase's range and under its caps (e.g. after
  // taking over from a manual setting, or a setting changed on the web page).
  dryFanPct_ = constrain(static_cast<int>(dryFanPct_), static_cast<int>(t.fanMinPct),
                         max(static_cast<int>(fanCeiling(t)), static_cast<int>(t.fanMinPct)));
  fanPct_    = dryFanPct_;
}

uint8_t ClimateControl::fanCeiling(const PhaseTargets& t) const {
  uint8_t ceiling = t.fanMaxPct;
  if (heatCapOn_ && heatCapPct_ < ceiling) ceiling = heatCapPct_;
  if (dryCapOn_  && dryCapPct_  < ceiling) ceiling = dryCapPct_;
  return ceiling;
}

// The humidity decision - see climate_control.h for the rules in words.
// ONE action per decision: the box needs a couple of minutes to show what it did.
void ClimateControl::decideFan(const PhaseTargets& t, float rh, float tempC, float heaterAvg, bool drying1) {
  const int   smallest = lroundf(live.fanStepPct);
  const int   biggest  = lroundf(live.fanStepMaxPct);
  const float shiftMax = live.aimShiftMaxC;
  const float middle   = (t.rhLow + t.rhHigh) / 2.0f;

  trendRh_ = isnan(prevRh_) ? 0.0f : rh - prevRh_;   // + = climbing since last time
  prevRh_  = rh;
  const bool rising  = trendRh_ >  FAN_TREND_RH;
  const bool falling = trendRh_ < -FAN_TREND_RH;

  // How is the heater doing? (Comparisons with NAN are false: no heat = neither.)
  const bool heats = !isnan(aimC_);
  flatOut_ = heats && heaterAvg >= HEATER_FLAT_OUT_PCT && tempC < aimC_ - FLAT_OUT_BELOW_C;
  spare_   = heats && heaterAvg <  HEATER_SPARE_PCT    && tempC > aimC_ - AT_AIM_C;

  // Heat first (less air while the heater is flat out) assumes the damp comes
  // from the ROOM's air, so more air only cools the box. Not in Drying 1: the
  // meat is at its wettest and dripping, the damp comes from INSIDE the box,
  // and air is what carries it out. (Simulated with a drip puddle: in a cool,
  // humid room heat-first left Drying 1 at 76 % RH; air first, 70 %.)
  const bool heatFirst = flatOut_ && !drying1;

  if (heatWait_ > 0) heatWait_--;
  if (heatRest_ > 0) heatRest_--;

  // Comfortably back in the band: the dry cap lifts.
  if (dryCapOn_ && rh >= middle) dryCapOn_ = false;
  // The heater has room again: the heat cap lifts, a small step at a time.
  if (heatCapOn_ && spare_ && heatWait_ == 0) {
    heatCapPct_ += smallest;
    if (heatCapPct_ >= t.fanMaxPct) heatCapOn_ = false;
  }

  // int, not uint8_t: "20 - 4" style sums must be allowed to go below the
  // range for a moment, before constrain() pulls them back in.
  int    next = dryFanPct_;
  int8_t move = 0;

  if (rh > t.rhHigh) {                                       // ---------- too damp
    downStep_ = smallest;
    if (!isnan(heatRefRh_) && heatWait_ == 0) {
      // Did the last heat-first step pay? Judged once its wait is over.
      if (rh > heatRefRh_ + HEAT_FIRST_WORSE_RH) {
        next       += smallest;                               // damper than before: undo it...
        heatCapPct_ = next;
        heatRest_   = HEAT_FIRST_REST;                        // ...and don't try again for 30 min
        fanWhy_ = "less air made it damper: back up, heat-first rests 30 min";
      } else {
        fanWhy_ = "less air didn't make it damper: keep it";
      }
      heatRefRh_ = NAN;
    } else if (spare_ && shiftC_ < shiftMax) {
      shiftC_ = min(shiftC_ + AIM_SHIFT_STEP_C, shiftMax);  // 1. warmer air holds more water
      fanWhy_ = "too damp, heater has room: aim warmer";
    } else if (heatFirst && heatRest_ == 0 && heatWait_ == 0 && dryFanPct_ > t.fanMinPct) {
      next       -= smallest;                                 // 2. heat first: less air
      move        = -1;
      heatCapOn_  = true;
      heatCapPct_ = max(next, static_cast<int>(t.fanMinPct));
      heatWait_   = HEAT_FIRST_WAIT;
      heatRefRh_  = rh;
      fanWhy_ = "too damp, but the heater is flat out: less air (heat first)";
    } else if (!heatFirst && dryFanPct_ < fanCeiling(t)) {
      // 3. more air. Still climbing after a step up? That step wasn't enough,
      // so the next one doubles (2 -> 4 -> 8 -> 16 %).
      upStep_ = (lastMove_ > 0 && rising) ? min(upStep_ * 2, biggest) : smallest;
      next   += upStep_;
      move    = +1;
      fanWhy_ = upStep_ > smallest ? "too damp and still climbing: more air, faster" : "too damp: more air";
    } else if (flatOut_ && dryFanPct_ <= t.fanMinPct && shiftC_ > 0.0f) {
      // The heater can't even reach the warmer aim: back towards the recipe's.
      shiftC_ = max(shiftC_ - AIM_SHIFT_STEP_C, 0.0f);
      fanWhy_ = "too damp, heater flat out at the lowest fan: warm shift taken back";
    } else {
      fanWhy_ = "too damp: nothing more to give (damp room air)";
    }
    if (move <= 0) upStep_ = smallest;
  } else if (rh < t.rhLow) {                                 // ---------- too dry
    upStep_    = smallest;
    heatRefRh_ = NAN;
    if (shiftC_ > 0.0f) {
      shiftC_ = max(shiftC_ - AIM_SHIFT_STEP_C, 0.0f);      // 1. take back the warm shift
      fanWhy_ = "too dry: warm shift taken back";
    } else if (dryFanPct_ > t.fanMinPct) {
      downStep_ = (lastMove_ < 0 && falling) ? min(downStep_ * 2, biggest) : smallest;
      next     -= downStep_;                                  // 2. less air, and a dry cap
      move      = -1;
      fanWhy_   = downStep_ > smallest ? "too dry and still falling: less air, faster, capped" : "too dry: less air, capped";
    } else if (shiftC_ > -shiftMax) {
      shiftC_ = max(shiftC_ - AIM_SHIFT_STEP_C, -shiftMax); // 3. cooler air dries less
      fanWhy_ = "too dry, fan at its minimum: aim cooler";
    } else {
      fanWhy_ = "too dry: nothing more to give (dry room air)";
    }
  } else {                                                   // ---------- in the band
    upStep_ = downStep_ = smallest;
    heatRefRh_ = NAN;
    // A shift drifts back towards 0 - but only from the side where that's safe.
    if (shiftC_ > 0.0f && rh < middle)      shiftC_ = max(shiftC_ - AIM_SHIFT_STEP_C, 0.0f);
    else if (shiftC_ < 0.0f && rh > middle) shiftC_ = min(shiftC_ + AIM_SHIFT_STEP_C, 0.0f);
    fanWhy_ = (dryCapOn_ || heatCapOn_) ? "in the band: hold (capped)" : "in the band: hold";
  }

  dryFanPct_ = constrain(next, static_cast<int>(t.fanMinPct),
                         max(static_cast<int>(fanCeiling(t)), static_cast<int>(t.fanMinPct)));
  if (move < 0 && rh < t.rhLow) {   // too dry: the fan stays at or below here for now
    dryCapOn_  = true;
    dryCapPct_ = dryFanPct_;
  }
  lastMove_ = move;
}

// "Out of reach": the controller has nothing left to give and the reading
// STILL isn't where it should be. This just tells you, so a slow batch has a
// reason. Comparisons with NAN (no average yet) are always false, so nothing
// is raised before the first data.
void ClimateControl::checkWarnings(const PhaseTargets& t, bool aimIsFloor) {
  const bool  heats    = !isnan(aimC_);
  const bool  fanAtMin = dryFanPct_ <= t.fanMinPct;
  const bool  fanAtTop = dryFanPct_ >= fanCeiling(t);
  const float shiftMax = live.aimShiftMaxC;
  const bool  condition[WARN_CLIMATE_COUNT] = {
    // TEMP_LOW: flat out with the fan already as low as it goes
    flatOut_ && fanAtMin && lastPeriodC_ < aimC_ - WARN_TEMP_LOW_C,
    // TEMP_HIGH: the heater off and the air well above the aim (not Drying 1: its aim is a floor)
    heats && !aimIsFloor && heaterPi_.atMin() && lastPeriodC_ > aimC_ + WARN_TEMP_HIGH_C,
    // AIR_DAMP (a notice): too damp, more air can't help (at its top, or held by
    // heat first), and no more warmth to add
    lastAvgRh_ > t.rhHigh && (fanAtTop || (flatOut_ && fanAtMin)) && (!heats || !spare_ || shiftC_ >= shiftMax),
    // RH_LOW: too dry with the fan at its minimum and the aim shifted as cool as it goes
    lastAvgRh_ < t.rhLow && fanAtMin && (!heats || shiftC_ <= -shiftMax),
    // MOULD_RISK
    lastAvgRh_ > WARN_MOULD_RH,
  };

  const uint32_t now = millis();
  for (uint8_t i = 0; i < WARN_CLIMATE_COUNT; i++) {
    if (!warnFlags_[i].update(condition[i], now)) continue;   // no change for this one

    const uint16_t bit = 1 << i;
    const char* kind = (bit & WARN_NOTICES) ? "NOTICE" : "WARNING";
    if (warnFlags_[i].on()) {
      warnings_ |= bit;                        // switch this bit on
      Serial.printf("%s: %s - %s\n", kind, WARN_NAME[i], WARN_TEXT[i]);
    } else {
      warnings_ &= ~bit;                       // ~ flips every bit, so this switches just this one off
      Serial.printf("%s over: %s\n", kind, WARN_NAME[i]);
    }
  }
}

void ClimateControl::clearWarnings() {
  for (SlowFlag& f : warnFlags_) f.reset();   // "for each flag f in the array"
  warnings_    = 0;
  lastAvgC_    = NAN;
  lastAvgRh_   = NAN;
  lastPeriodC_ = NAN;
  heaterAvg_   = NAN;
  resetFanController();
}

void ClimateControl::resetFanController() {
  prevRh_     = NAN;
  trendRh_    = NAN;
  upStep_     = downStep_ = static_cast<uint8_t>(lroundf(live.fanStepPct));
  lastMove_   = 0;
  dryCapOn_   = false;
  dryCapPct_  = 100;
  heatCapOn_  = false;
  heatCapPct_ = 100;
  heatWait_   = 0;
  heatRest_   = 0;
  heatRefRh_  = NAN;
  shiftC_     = 0.0f;
  flatOut_    = false;
  spare_      = false;
  fanWhy_     = "waiting for the first average";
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
