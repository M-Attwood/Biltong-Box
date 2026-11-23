// button.cpp - see button.h for the behaviour.

#include "button.h"

Button::Button(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs)
    : input_(pin, /*activeLow=*/true, /*internalPullup=*/true, debounceMs),
      longPressMs_(longPressMs) {}

void Button::begin() {
  input_.begin();
  // Held at power-up? Treat it as already handled, so it can't start/stop a batch.
  longFired_ = input_.active();
}

Button::Event Button::update() {
  const uint32_t now = millis();

  switch (input_.update()) {
    case DebouncedInput::Edge::Activated:     // press began
      pressedAt_ = now;
      longFired_ = false;
      break;

    case DebouncedInput::Edge::Deactivated:   // released
      if (!longFired_) return Event::ShortPress;
      break;

    case DebouncedInput::Edge::None:
      break;
  }

  // Long press fires while still held, once per press.
  if (input_.active() && !longFired_ && now - pressedAt_ >= longPressMs_) {
    longFired_ = true;
    return Event::LongPress;
  }

  return Event::None;
}
