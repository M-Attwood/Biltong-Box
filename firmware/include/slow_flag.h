// slow_flag.h - a true/false flag that only changes once a condition has held
// for a set time. The same idea as the button debounce, but in minutes:
// a condition must be TRUE for onMs before the flag switches on, and FALSE
// for offMs before it switches off. Brief blips never get through.
//
// Header-only: functions written inside the class body are automatically
// "inline", so this can be included from several .cpp files.

#pragma once
#include <Arduino.h>

class SlowFlag {
public:
  SlowFlag(uint32_t onMs, uint32_t offMs) : onMs_(onMs), offMs_(offMs) {}

  // Feed it the condition now. Returns true when the flag has just CHANGED.
  bool update(bool condition, uint32_t nowMs) {
    if (condition == on_) {          // agrees with the flag: nothing pending
      timing_ = false;
      return false;
    }
    if (!timing_) {                  // just started to disagree: start the clock
      timing_  = true;
      sinceMs_ = nowMs;
      return false;
    }
    const uint32_t needMs = on_ ? offMs_ : onMs_;
    if (nowMs - sinceMs_ < needMs) return false;   // not long enough yet

    on_     = condition;             // held long enough: accept it
    timing_ = false;
    return true;
  }

  void reset()    { on_ = false; timing_ = false; }
  bool on() const { return on_; }

private:
  uint32_t onMs_;
  uint32_t offMs_;
  bool     on_      = false;
  bool     timing_  = false;
  uint32_t sinceMs_ = 0;
};
