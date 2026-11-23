// heater.h - the 2 x 30 W heater pads, switched by the MOSFET module.
//
// The heater can only be fully ON or fully OFF. To get "30 % heat" we use
// TIME-PROPORTIONING: every 2-second window, it's ON for 30 % of the time
// (0.6 s) and OFF for the rest. The pads and the box air are far too slow to
// notice the flicker, so they simply see 30 % of 60 W = 18 W.
//
// Time limits on high heat: full power is allowed, but not for long. Long
// stretches of high power build heat up where the pads touch their mounting
// and the plastic tub. So (the numbers are in config.h):
//   above 80 %:  at most 10 min, then held at 80 %
//   above 60 %:  at most 30 min, then held at 60 %
//   60 % (36 W) and below: no limit
// Each limit is a HeatBudget (below). They live in here, so they apply to
// whoever sets the heat: the brain, the keys or a test.
//
// Safety: the heater only runs while update() is told it's ALLOWED. main.cpp
// decides that (fan spinning, door shut, sensor OK, air not too hot, no fault).
// Anything else - booting, crashed, unplugged - and the 10k pull-down on the
// module holds it OFF.

#pragma once
#include <Arduino.h>

// One time limit, as a "leaky bucket". Every second spent ABOVE abovePct adds
// a second to it; every second at or below drains it again, more slowly. When
// it's full, the heater is HELD at abovePct until the bucket has fully drained.
// A bucket can't be fooled the way a simple timer can: heat that dips just
// under the line for a moment and goes straight back up hardly drains it.
class HeatBudget {
public:
  HeatBudget(uint8_t abovePct, uint32_t maxSeconds) : abovePct_(abovePct), maxS_(maxSeconds) {}

  void tick(uint8_t appliedPct);          // once a second: the heat the pads really got
  void restore(float usedS, bool held);   // after a reboot (see heater.cpp)
  void setMaxSeconds(float s) { maxS_ = s; }   // the Under the hood page can retune it

  bool    held() const     { return held_; }
  uint8_t abovePct() const { return abovePct_; }
  float   usedS() const    { return usedS_; }
  float   maxS() const     { return maxS_; }

private:
  const uint8_t abovePct_;
  float         maxS_;      // not const: settable within a capped range (settings.cpp)
  float usedS_ = 0.0f;   // seconds in the bucket
  bool  held_  = false;  // full: hold the heat at abovePct until it's empty again
};

class Heater {
public:
  explicit Heater(int pin);

  void begin();                      // call FIRST in setup(): drives the pin LOW (OFF)
  void setPercent(uint8_t pct);      // the heat we'd like, 0-100 %
  void update(bool allowed);         // call every loop(): switches the pin on/off

  uint8_t percent() const          { return percent_; }                          // what we asked for
  uint8_t limitPct() const;                                                      // the most allowed RIGHT NOW: 100, 80 or 60
  uint8_t effectivePercent() const { return min(percent_, limitPct()); }         // asked for, after the time limits
  uint8_t appliedPercent() const   { return allowed_ ? effectivePercent() : 0; } // what's really happening
  bool    isOn() const             { return on_; }                               // the pin, right now

  // The time limits' minutes come from the settings (capped at 20 / 60 min).
  void setLimits(float topSeconds, float highSeconds) { top_.setMaxSeconds(topSeconds); high_.setMaxSeconds(highSeconds); }
  const HeatBudget& topBudget() const  { return top_; }    // above 80 %
  const HeatBudget& highBudget() const { return high_; }   // above 60 %

private:
  void drive(bool on);
  void tickBudgets();

  const int pin_;
  uint8_t   percent_       = 0;
  bool      allowed_       = false;
  bool      on_            = false;
  uint32_t  windowStartMs_ = 0;
  uint32_t  budgetMs_      = 0;      // when the time limits were last charged

  HeatBudget top_;                   // above 80 %: the short limit
  HeatBudget high_;                  // above 60 %: the longer limit
};
