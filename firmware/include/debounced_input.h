// debounced_input.h - one digital input (button, reed switch...) with debounce.
//
// "Active" is the meaningful state: pressed for a button, magnet present for a
// reed switch. The class hides whether that's HIGH or LOW on the pin.
//
// Debounce: a settle timer. Every raw change restarts the timer; the debounced
// state only changes once the pin has held one level for debounceMs. This
// rejects contact bounce AND short electrical glitches.

#pragma once
#include <Arduino.h>

class DebouncedInput {
public:
  enum class Edge : uint8_t { None, Activated, Deactivated };

  // activeLow:      true if "active" reads LOW on the pin
  // internalPullup: true to switch on the chip's pull-up
  //                 (GPIO 34-39 don't have one: use an external resistor)
  DebouncedInput(uint8_t pin, bool activeLow, bool internalPullup, uint32_t debounceMs);

  void begin();     // call once in setup()
  Edge update();    // call every loop(); reports a debounced change, if one just happened

  bool active() const { return stable_; }

private:
  bool readRaw() const;

  const uint8_t  pin_;
  const bool     activeLow_;
  const bool     internalPullup_;
  const uint32_t debounceMs_;

  bool     raw_          = false;   // last raw sample (true = active)
  bool     stable_       = false;   // debounced state
  uint32_t rawChangedAt_ = 0;       // millis() of the last raw change
};
