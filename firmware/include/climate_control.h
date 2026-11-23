// climate_control.h - the "brain": works out the heater % and fan % the box
// should run at, from the batch state and the temperature/humidity.
//
// It only RECOMMENDS. main.cpp decides whether to use its numbers (AUTO mode)
// or the keys' (MANUAL mode), and the safety interlocks in main.cpp still have
// the last word on the heater either way.
//
//   READY      heater off, fan off
//   drying     heater: PI loop on the air temperature, every 10 s on a 10 s average
//              fan:    humidity controller, a decision every 2 min on a 2 min
//                      average and its trend: faster steps while the humidity
//                      keeps climbing, and a dry cap when the air gets too dry
//                      (v1.1.0, see runFanBand). Temperature comes first: it
//                      won't speed up for humidity while the heater is maxed
//                      and the air is too cold.
//              warnings: "out of reach" checks every 2 min (warnings.h)
//   PAUSED     heater off, fan FAN_PAUSED_PCT; drying settings and warnings kept for the resume
//   FAULT      heater off, fan by fault: sensor -> FAN_SENSOR_FAULT_PCT, stall/over-temp -> 100 %
//   DONE       heater off, fan FAN_DONE_PCT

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

class ClimateControl {
public:
  // Call every loop(). heaterAllowed = the interlocks would let the heater run right now.
  // heaterLimitPct = the most the heater will give right now (its time limits: 100, 80 or 60).
  void update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed, uint8_t heaterLimitPct);

  // Be ready to take over from these outputs, so nothing jumps when AUTO
  // resumes ("bumpless transfer"). main.cpp calls it every loop in MANUAL.
  void takeOverFrom(uint8_t heaterPct, uint8_t fanPct);

  uint8_t heaterPct() const { return heaterPct_; }   // the heat it recommends, 0-100 %
  uint8_t fanPct() const    { return fanPct_; }      // the fan speed it recommends, 0-100 %
  const PhaseTargets* targets() const { return targets_; }   // what it aims for (nullptr if not drying)
  uint16_t warnings() const { return warnings_; }    // active warnings, as WARN_ bit flags

  void setDebug(bool on) { debug_ = on; }            // print every PI and fan step ('p' key)
  bool debug() const     { return debug_; }

  // For the Under the hood page.
  const PiController& pi() const { return heaterPi_; }
  float       avgTempC() const    { return lastAvgC_; }   // the PI's latest 10 s average (NAN = none yet)
  float       avgRh() const       { return lastAvgRh_; }  // the fan's latest 2 min average
  float       rhTrend() const     { return trendRh_; }    // %RH moved since the decision before (+ = climbing)
  uint8_t     fanUpStep() const   { return upStep_; }
  uint8_t     fanDownStep() const { return downStep_; }
  bool        dryCapOn() const    { return dryCapOn_; }
  uint8_t     dryCapPct() const   { return dryCapPct_; }
  const char* fanDecision() const { return fanWhy_; }     // the last decision, in words

private:
  void runDrying(Batch::Phase phase, const ClimateSensor& climate, bool heaterAllowed);
  void runHeaterPi(const PhaseTargets& t, bool heaterAllowed);
  void runFanBand(const PhaseTargets& t);
  void checkWarnings(const PhaseTargets& t);
  void clearWarnings();
  static uint8_t faultFanPct(uint8_t faultCode);

  uint8_t heaterPct_ = 0;
  uint8_t fanPct_    = 0;
  const PhaseTargets* targets_ = nullptr;
  bool    debug_     = false;

  // The drying settings, kept separately so a pause or fault doesn't lose them.
  uint8_t      dryFanPct_  = 0;
  Batch::Phase lastDrying_ = Batch::Phase::Ready;   // which drying phase they belong to (Ready = none yet)

  // A sample a second; each loop decides on its own average.
  uint32_t lastSampleMs_ = 0;
  Averager tempAvg_;                // 10 s, for the heater PI
  Averager rhAvg_;                  // 2 min, for the fan band
  float    lastAvgC_  = NAN;        // the latest averages, for the warnings
  float    lastAvgRh_ = NAN;

  // The fan controller's memory (v1.1.0): see runFanBand().
  float       prevRh_    = NAN;           // the decision before's average, for the trend
  float       trendRh_   = NAN;           // %RH moved since then (+ = climbing)
  uint8_t     upStep_    = FAN_STEP_PCT;  // the next step up (doubles while it keeps climbing)
  uint8_t     downStep_  = FAN_STEP_PCT;  // the next step down (doubles while it keeps falling)
  int8_t      lastMove_  = 0;             // the last decision: +1 up, -1 down, 0 held
  bool        dryCapOn_  = false;         // too dry: the fan may not go above dryCapPct_
  uint8_t     dryCapPct_ = 100;
  const char* fanWhy_    = "waiting for the first average";
  void resetFanController();

  // The PI's output can never exceed the heater's real limit - see anti-windup.
  // It starts at HEATER_MAX_PCT; update() moves it with the heater's time limits.
  PiController heaterPi_{ HEATER_KP, HEATER_TI_S, 0.0f, static_cast<float>(HEATER_MAX_PCT) };

  // One slow flag per climate warning (bits 0-4), in WARN_ bit order.
  uint16_t warnings_ = 0;
  SlowFlag warnFlags_[WARN_CLIMATE_COUNT] = {
    { WARN_ON_MS,       WARN_OFF_MS },   // TEMP_LOW
    { WARN_ON_MS,       WARN_OFF_MS },   // TEMP_HIGH
    { WARN_ON_MS,       WARN_OFF_MS },   // RH_HIGH
    { WARN_ON_MS,       WARN_OFF_MS },   // RH_LOW
    { WARN_MOULD_ON_MS, WARN_OFF_MS },   // MOULD_RISK
  };
};
