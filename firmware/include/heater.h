// heater.h - the 2 x 30 W heater pads, switched by the MOSFET module.
//
// The heater can only be fully ON or fully OFF. To get "30 % heat" we use
// TIME-PROPORTIONING: every 2-second window, it's ON for 30 % of the time
// (0.6 s) and OFF for the rest. The pads and the box air are far too slow to
// notice the flicker, so they simply see 30 % of 60 W = 18 W.
//
// v1.2.0: no more time limits on high heat. Batch 1 showed them holding the
// heater at 60 % for most of Drying 2, with the air 1-2.5 C below its aim
// (test_logs/batch_0005_findings.md). Full power is allowed for as long as
// the brain asks for it. What still protects the box (main.cpp):
//   - the 35 C air ceiling (a fault, heater off until it's below 33 C)
//   - the interlocks: sensor OK, fan proven spinning, door shut, no fault
//   - the watchdog
//
// Safety: the heater only runs while update() is told it's ALLOWED. main.cpp
// decides that. Anything else - booting, crashed, unplugged - and the 10k
// pull-down on the module holds it OFF.

#pragma once
#include <Arduino.h>

class Heater {
public:
  explicit Heater(int pin);

  void begin();                      // call FIRST in setup(): drives the pin LOW (OFF)
  void setPercent(uint8_t pct);      // the heat we'd like, 0-100 %
  void update(bool allowed);         // call every loop(): switches the pin on/off

  uint8_t percent() const        { return percent_; }                 // what we asked for
  uint8_t appliedPercent() const { return allowed_ ? percent_ : 0; }  // what's really happening
  bool    isOn() const           { return on_; }                      // the pin, right now

private:
  void drive(bool on);

  const int pin_;
  uint8_t   percent_       = 0;
  bool      allowed_       = false;
  bool      on_            = false;
  uint32_t  windowStartMs_ = 0;
};
