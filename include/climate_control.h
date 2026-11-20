// climate_control.h - the "brain": works out the heater % and fan % the box
// should run at, from the batch state and the temperature/humidity.
//
// It only RECOMMENDS. main.cpp decides whether to use its numbers (AUTO mode)
// or the keys' (MANUAL mode), and the safety interlocks in main.cpp still have
// the last word on the heater either way.
//
//   READY      heater off, fan off
//   drying     heater: PI loop on temperature (piece 2)
//              fan:    humidity band (piece 3). For now it sits at the phase's start value
//   PAUSED     heater off, fan FAN_PAUSED_PCT; the drying settings are kept for the resume
//   FAULT      heater off, fan by fault: sensor -> FAN_SENSOR_FAULT_PCT, stall/over-temp -> 100 %
//   DONE       heater off, fan FAN_DONE_PCT

#pragma once
#include <Arduino.h>
#include "batch.h"
#include "climate_sensor.h"

class ClimateControl {
public:
  // Call every loop(). heaterAllowed = the interlocks would let the heater run right now.
  void update(const Batch& batch, const ClimateSensor& climate, bool heaterAllowed);

  // Switching MANUAL -> AUTO: carry on from the outputs as they are now, so
  // nothing jumps ("bumpless transfer").
  void takeOverFrom(uint8_t heaterPct, uint8_t fanPct);

  uint8_t heaterPct() const { return heaterPct_; }   // the heat it recommends, 0-100 %
  uint8_t fanPct() const    { return fanPct_; }      // the fan speed it recommends, 0-100 %

private:
  void runDrying(Batch::Phase phase, const ClimateSensor& climate, bool heaterAllowed);
  static uint8_t faultFanPct(uint8_t faultCode);

  uint8_t heaterPct_ = 0;
  uint8_t fanPct_    = 0;

  // The drying settings, kept separately so a pause or fault doesn't lose them.
  uint8_t      dryFanPct_  = 0;
  Batch::Phase lastDrying_ = Batch::Phase::Ready;   // which drying phase they belong to (Ready = none yet)
};
