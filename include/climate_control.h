// climate_control.h - the "brain": works out the heater % and fan % the box
// should run at, from the batch state and the temperature/humidity.
//
// It only RECOMMENDS. main.cpp decides whether to use its numbers (AUTO mode)
// or the keys' (MANUAL mode), and the safety interlocks in main.cpp still have
// the last word on the heater either way.
//
//   READY      heater off, fan off
//   drying     heater: PI loop on the air temperature, every 10 s on a 10 s average
//              fan:    humidity band (piece 3). For now it sits at the phase's start value
//   PAUSED     heater off, fan FAN_PAUSED_PCT; the drying settings are kept for the resume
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

class ClimateControl {
public:
  // Call every loop(). heaterAllowed = the interlocks would let the heater run right now.
  void update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed);

  // Be ready to take over from these outputs, so nothing jumps when AUTO
  // resumes ("bumpless transfer"). main.cpp calls it every loop in MANUAL.
  void takeOverFrom(uint8_t heaterPct, uint8_t fanPct);

  uint8_t heaterPct() const { return heaterPct_; }   // the heat it recommends, 0-100 %
  uint8_t fanPct() const    { return fanPct_; }      // the fan speed it recommends, 0-100 %
  float   targetC() const   { return targetC_; }     // the air temperature it aims for (NAN if not drying)

  void setDebug(bool on) { debug_ = on; }            // print every PI step ('p' key)
  bool debug() const     { return debug_; }

private:
  void runDrying(Batch::Phase phase, const ClimateSensor& climate, bool heaterAllowed);
  void runHeaterPi(const PhaseTargets& t, bool heaterAllowed);
  static uint8_t faultFanPct(uint8_t faultCode);

  uint8_t heaterPct_ = 0;
  uint8_t fanPct_    = 0;
  float   targetC_   = NAN;
  bool    debug_     = false;

  // The drying settings, kept separately so a pause or fault doesn't lose them.
  uint8_t      dryFanPct_  = 0;
  Batch::Phase lastDrying_ = Batch::Phase::Ready;   // which drying phase they belong to (Ready = none yet)

  // Temperature: a sample a second, averaged, then one PI step on the average.
  // The PI's output can never exceed the heater's real cap - see anti-windup.
  PiController heaterPi_{ HEATER_KP, HEATER_TI_S, 0.0f, static_cast<float>(HEATER_MAX_PCT) };
  Averager     tempAvg_;
  uint32_t     lastSampleMs_ = 0;
};
