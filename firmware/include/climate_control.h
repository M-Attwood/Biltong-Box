// climate_control.h - the "brain": works out the heater % and fan % the box
// should run at, from the batch state and the temperature/humidity.
//
// It only RECOMMENDS. main.cpp decides whether to use its numbers (AUTO mode)
// or the keys' (MANUAL mode), and the safety interlocks in main.cpp still have
// the last word on the heater either way.
//
//   READY      heater off, fan off
//   drying     heater: PI loop on the air temperature, every 10 s on a 10 s average,
//                      aiming at the phase's aim PLUS a shift (below)
//              fan + shift: the humidity controller, one decision every 2 min
//                      (decideFan) - v1.2.0, designed from batch 1's log and
//                      tested on a model of the box (tools/climate_sim.py)
//              warnings: "out of reach" checks every 2 min (warnings.h)
//   PAUSED     heater off, fan FAN_PAUSED_PCT; drying settings and warnings kept for the resume
//   FAULT      heater off, fan by fault: sensor -> FAN_SENSOR_FAULT_PCT, stall/over-temp -> 100 %
//   DONE       heater off, fan FAN_DONE_PCT
//
// WHY THE HEATER AND FAN DECIDE TOGETHER (v1.2.0)
// Humidity is how full the air is of water, compared with how much it COULD
// hold - and warm air can hold more. So two things lower it:
//   - more air: swaps the box's damp air for room air
//   - more heat: the same water in warmer air is a lower %
// But more air also carries heat out. Batch 1 (60 W heater, ~22.5 C room)
// couldn't even hold its 27.5 C aim, and the fan barely moved the water in the
// air. There, more air made it COLDER and no drier. So the fan and the aim are
// decided together, each 2 min, in this order:
//   too damp  1. the heater has room to spare -> aim 0.5 C warmer (up to +2 C)
//             2. the heater is flat out and the air below its aim -> LESS air
//                (heat first). Checked: if the next look finds it damper than
//                before that step, it's undone and heat-first rests 30 min.
//                Not in Drying 1: the meat is wettest and dripping, the damp
//                comes from inside the box, and air is what carries it out.
//             3. otherwise -> more air (the step doubles while it keeps climbing)
//   too dry   1. take back a warm shift  2. less air, and a DRY CAP until the
//             humidity is back over the band's middle (fast dry air case-hardens)
//             3. the fan at its minimum -> aim 0.5 C cooler (down to -2 C)
//   in band   hold; a shift drifts back towards 0 from the safe side
// In a model of the box (5 rooms x 2 fans, with the drip puddle), this reached
// 45 % lost ~15 h sooner than batch 1's firmware on average, and cut the time
// the air spent too dry in dry rooms by about a third.

#pragma once
#include <Arduino.h>
#include "batch.h"
#include "climate_sensor.h"
#include "config.h"
#include "recipe.h"
#include "pi_controller.h"
#include "averager.h"
#include "slow_flag.h"
#include "warnings.h"

// Grams of water in a cubic metre of air, from temperature and RH. Unlike RH
// it doesn't change when the same air warms up - so it shows what the fan does.
float absoluteHumidity(float tempC, float rh);

class ClimateControl {
public:
  // Call every loop(). heaterAllowed = the interlocks would let the heater run right now.
  void update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed);

  // Be ready to take over from these outputs, so nothing jumps when AUTO
  // resumes ("bumpless transfer"). main.cpp calls it every loop in MANUAL.
  void takeOverFrom(uint8_t heaterPct, uint8_t fanPct);

  uint8_t heaterPct() const { return heaterPct_; }   // the heat it recommends, 0-100 %
  uint8_t fanPct() const    { return fanPct_; }      // the fan speed it recommends, 0-100 %
  const PhaseTargets* targets() const { return targets_; }   // the phase's recipe (nullptr if not drying)
  float   aimC() const      { return aimC_; }        // what the heater aims for now, shift included (NAN = no heat)
  float   shiftC() const    { return shiftC_; }      // the warm (+) / cool (-) shift on the recipe's aim
  uint16_t warnings() const { return warnings_; }    // active warnings, as WARN_ bit flags

  void setDebug(bool on) { debug_ = on; }            // print every PI and fan step ('p' key)
  bool debug() const     { return debug_; }

  // For the Under the hood page.
  const PiController& pi() const { return heaterPi_; }
  float       avgTempC() const    { return lastAvgC_; }    // the PI's latest 10 s average (NAN = none yet)
  float       avgRh() const       { return lastAvgRh_; }   // the fan's latest 2 min average
  float       rhTrend() const     { return trendRh_; }     // %RH moved since the decision before (+ = climbing)
  float       heaterAvg() const   { return heaterAvg_; }   // the PI's average output over those 2 min
  bool        flatOut() const     { return flatOut_; }     // heater flat out, air below its aim
  bool        spare() const       { return spare_; }       // heater with room to spare, air at its aim
  uint8_t     fanUpStep() const   { return upStep_; }
  uint8_t     fanDownStep() const { return downStep_; }
  bool        dryCapOn() const    { return dryCapOn_; }
  uint8_t     dryCapPct() const   { return dryCapPct_; }
  bool        heatCapOn() const   { return heatCapOn_; }
  uint8_t     heatCapPct() const  { return heatCapPct_; }
  const char* fanDecision() const { return fanWhy_; }      // the last decision, in words

private:
  void runDrying(Batch::Phase phase, const ClimateSensor& climate, bool heaterAllowed);
  void runHeaterPi(bool heaterAllowed);
  void runFan(const PhaseTargets& t, bool drying1);
  void decideFan(const PhaseTargets& t, float rh, float tempC, float heaterAvg, bool drying1);
  uint8_t fanCeiling(const PhaseTargets& t) const;
  void checkWarnings(const PhaseTargets& t, bool aimIsFloor);
  void clearWarnings();
  void resetFanController();
  static uint8_t faultFanPct(uint8_t faultCode);

  uint8_t heaterPct_ = 0;
  uint8_t fanPct_    = 0;
  const PhaseTargets* targets_ = nullptr;
  float   aimC_      = NAN;
  bool    debug_     = false;

  // The drying settings, kept separately so a pause or fault doesn't lose them.
  uint8_t      dryFanPct_  = 0;
  Batch::Phase lastDrying_ = Batch::Phase::Ready;   // which drying phase they belong to (Ready = none yet)

  // A sample a second; each loop decides on its own average.
  uint32_t lastSampleMs_ = 0;
  Averager tempAvg_;                // 10 s, for the heater PI
  Averager rhAvg_;                  // 2 min, for the fan
  Averager periodTempAvg_;          // the same 2 min's temperature
  float    heaterSum_   = 0.0f;     // the PI's outputs over those 2 min...
  uint16_t heaterCount_ = 0;        // ...and how many
  float    lastAvgC_    = NAN;      // the latest averages, for the warnings
  float    lastAvgRh_   = NAN;
  float    lastPeriodC_ = NAN;
  float    heaterAvg_   = NAN;

  // The fan controller's memory: see decideFan().
  float       prevRh_     = NAN;            // the decision before's average, for the trend
  float       trendRh_    = NAN;            // %RH moved since then (+ = climbing)
  uint8_t     upStep_     = FAN_STEP_PCT;   // the next step up (doubles while it keeps climbing)
  uint8_t     downStep_   = FAN_STEP_PCT;   // the next step down (doubles while it keeps falling)
  int8_t      lastMove_   = 0;              // the last decision: +1 up, -1 down, 0 held
  bool        dryCapOn_   = false;          // too dry: the fan may not go above dryCapPct_
  uint8_t     dryCapPct_  = 100;
  bool        heatCapOn_  = false;          // heat first: the fan may not go above heatCapPct_
  uint8_t     heatCapPct_ = 100;
  uint8_t     heatWait_   = 0;              // decisions until heat-first may step (or be judged) again
  uint8_t     heatRest_   = 0;              // decisions heat-first is resting (a step didn't pay)
  float       heatRefRh_  = NAN;            // the humidity just before the last heat-first step
  float       shiftC_     = 0.0f;           // the warm (+) / cool (-) shift on the aim
  bool        flatOut_    = false;
  bool        spare_      = false;
  const char* fanWhy_     = "waiting for the first average";

  // The PI's output stays inside 0-100 %: see anti-windup in pi_controller.h.
  PiController heaterPi_{ HEATER_KP, HEATER_TI_S, 0.0f, static_cast<float>(HEATER_MAX_PCT) };

  // One slow flag per climate warning (bits 0-4), in WARN_ bit order.
  uint16_t warnings_ = 0;
  SlowFlag warnFlags_[WARN_CLIMATE_COUNT] = {
    { WARN_ON_MS,       WARN_OFF_MS },   // TEMP_LOW
    { WARN_ON_MS,       WARN_OFF_MS },   // TEMP_HIGH
    { WARN_ON_MS,       WARN_OFF_MS },   // AIR_DAMP (a notice)
    { WARN_ON_MS,       WARN_OFF_MS },   // RH_LOW
    { WARN_MOULD_ON_MS, WARN_OFF_MS },   // MOULD_RISK
  };
};
