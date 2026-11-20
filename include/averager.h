// averager.h - adds up readings so we can take their average (the "mean").
// Header-only: it's tiny. Used by the brain to decide on averaged readings
// (seconds to minutes), not on every single wobble.

#pragma once
#include <Arduino.h>

class Averager {
public:
  void     add(float x)    { sum_ += x; count_++; }
  void     clear()         { sum_ = 0.0f; count_ = 0; }
  uint16_t count() const   { return count_; }
  float    mean() const    { return count_ > 0 ? sum_ / count_ : NAN; }   // NAN = nothing added yet

private:
  float    sum_   = 0.0f;
  uint16_t count_ = 0;
};
