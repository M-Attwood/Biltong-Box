// pi_controller.cpp - see pi_controller.h for the maths.

#include "pi_controller.h"

PiController::PiController(float kp, float tiSeconds, float outMin, float outMax)
    : kp_(kp), ti_(tiSeconds), outMin_(outMin), outMax_(outMax) {}

void PiController::startFrom(float output) {
  startOutput_ = output;
  starting_    = true;
}

void PiController::setOutMax(float outMax) {
  outMax_ = outMax;
  // Pull the answer and the integral straight under a lowered limit, so nothing
  // keeps asking for heat the heater won't give (that would be windup).
  if (output_   > outMax_) output_   = outMax_;
  if (integral_ > outMax_) integral_ = outMax_;
}

void PiController::setTuning(float kp, float tiSeconds) {
  if (kp == kp_ && tiSeconds == ti_) return;
  // Keep P + I where it is: whatever P changes by, the integral takes back.
  const float newP = kp * error_;
  integral_ = constrain(integral_ + p_ - newP, outMin_, outMax_);
  p_  = newP;
  kp_ = kp;
  ti_ = tiSeconds;
}

float PiController::update(float setpoint, float measured, float dtSeconds, bool integrate) {
  const float error = setpoint - measured;
  error_ = error;
  p_ = kp_ * error;

  if (starting_) {
    // Bumpless start: choose the integral so that P + I comes out at exactly
    // the output we're starting from. Nothing jumps.
    integral_ = startOutput_ - p_;
    starting_ = false;
  } else if (integrate) {
    const float step = kp_ / ti_ * error * dtSeconds;

    // Guard 1: already at (or past) a limit and this step pushes further the
    // same way? Then it can't help - skip it. A step back AWAY from the limit
    // is always allowed, so the controller recovers straight away.
    const float wanted      = p_ + integral_;
    const bool  pushingUp   = wanted >= outMax_ && step > 0.0f;
    const bool  pushingDown = wanted <= outMin_ && step < 0.0f;
    if (!pushingUp && !pushingDown) integral_ += step;
  }

  // Guard 2: the integral alone never asks for more than the output can give.
  integral_ = constrain(integral_, outMin_, outMax_);

  output_ = constrain(p_ + integral_, outMin_, outMax_);
  return output_;
}
