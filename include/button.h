// button.h - debounced push button with short / long press events.
//
// Wiring: active-low. Pin -> button -> GND, internal pull-up enabled.
//
// Debounce: a "settle timer". Every raw edge restarts the timer; the
// debounced state only changes once the raw input has been stable for
// debounceMs. This rejects contact bounce and short noise spikes, at the
// cost of debounceMs of latency (30 ms: not noticeable).
//
// Events:
//   ShortPress - fires on RELEASE, if the press was shorter than longPressMs
//   LongPress  - fires WHILE HELD, as soon as longPressMs is reached
//                (so the user gets feedback without having to let go);
//                the following release is then swallowed.

#pragma once
#include <Arduino.h>

class Button {
public:
  enum class Event : uint8_t { None, ShortPress, LongPress };

  explicit Button(uint8_t pin, uint32_t debounceMs = 30, uint32_t longPressMs = 1500);

  void begin();     // call once in setup()
  Event update();   // call every loop(); returns at most one event per call

  bool isPressed() const { return stable_; }  // debounced level

private:
  const uint8_t  pin_;
  const uint32_t debounceMs_;
  const uint32_t longPressMs_;

  bool     raw_          = false;  // last raw sample (true = pressed)
  bool     stable_       = false;  // debounced state
  uint32_t rawChangedAt_ = 0;      // millis() of the last raw edge
  uint32_t pressedAt_    = 0;      // millis() when the debounced press began
  bool     longFired_    = false;  // LongPress already sent for this press

  bool readRaw() const { return digitalRead(pin_) == LOW; }  // active-low
};
