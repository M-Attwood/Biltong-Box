// button.h - push button with short / long press events.
//
// Wiring: active-low. Pin -> button -> GND, internal pull-up enabled.
// Debouncing is done by DebouncedInput; this class only adds the timing
// that turns presses into events:
//
//   ShortPress - fires on RELEASE, if the press was shorter than longPressMs
//   LongPress  - fires WHILE HELD, as soon as longPressMs is reached
//                (the following release is then ignored)
//
// A press that's already held at power-up is ignored entirely.

#pragma once
#include <Arduino.h>
#include "debounced_input.h"

class Button {
public:
  enum class Event : uint8_t { None, ShortPress, LongPress };

  explicit Button(uint8_t pin, uint32_t debounceMs = 30, uint32_t longPressMs = 1500);

  void begin();     // call once in setup()
  Event update();   // call every loop(); returns at most one event per call

  bool isPressed() const { return input_.active(); }

private:
  DebouncedInput input_;          // the debounced pin (a Button HAS a DebouncedInput)
  const uint32_t longPressMs_;

  uint32_t pressedAt_ = 0;        // millis() when the current press began
  bool     longFired_ = false;    // LongPress already sent for this press
};
