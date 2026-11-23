// pi_controller.h - a PI (proportional + integral) controller with anti-windup.
//
//   error  = setpoint - measured          (+ = below target, wants more output)
//   P      = Kp x error                   reacts to how far off we are NOW
//   I      = I + (Kp / Ti) x error x dt   builds up while an error lasts
//   output = P + I, clipped to outMin..outMax
//
// Ti ("integral time") is how long a steady error takes to add another
// Kp x error to the output. Bigger Ti = gentler, slower integral.
//
// Anti-windup: an output stuck at its limit can't do more, so the integral
// must not keep growing ("winding up"). Two guards:
//   1. Don't integrate further INTO a limit (or when told not to).
//   2. The integral on its own never goes past the output's limits.
// Without them, a long stretch at the limit would leave a huge integral that
// takes ages to unwind - and the heater would overshoot afterwards.

#pragma once
#include <Arduino.h>

class PiController {
public:
  PiController(float kp, float tiSeconds, float outMin, float outMax);

  // One control step. dtSeconds = time since the last step.
  // integrate = false freezes the integral (e.g. while the heater is blocked).
  float update(float setpoint, float measured, float dtSeconds, bool integrate);

  // Make the NEXT update() carry on smoothly from this output ("bumpless").
  void startFrom(float output);

  // Move the top limit while running: the heater's time limits lower it to
  // 80 % or 60 % for a while. Anti-windup then works against the REAL limit.
  void setOutMax(float outMax);

  // New gains while running (the Under the hood page). Bumpless: the integral
  // is adjusted so the output doesn't jump just because Kp changed.
  void setTuning(float kp, float tiSeconds);

  float output() const { return output_; }
  float pTerm() const  { return p_; }          // for the debug print
  float iTerm() const  { return integral_; }
  float error() const  { return error_; }      // the last step's aim - measured
  float outMax() const { return outMax_; }     // the ceiling right now
  float kp() const     { return kp_; }
  float tiSeconds() const { return ti_; }
  bool  atMax() const  { return output_ >= outMax_; }
  bool  atMin() const  { return output_ <= outMin_; }

private:
  float       kp_;                   // not const: the Under the hood page can retune them
  float       ti_;
  const float outMin_;
  float       outMax_;          // not const: the heater's time limits move it (setOutMax)

  float integral_    = 0.0f;
  float error_       = 0.0f;
  float p_           = 0.0f;
  float output_      = 0.0f;
  bool  starting_    = true;    // the next update() should start from startOutput_
  float startOutput_ = 0.0f;
};
