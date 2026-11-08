// button.cpp - see button.h for the behaviour.

#include "button.h"

Button::Button(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs)
    : pin_(pin), debounceMs_(debounceMs), longPressMs_(longPressMs) {}

void Button::begin() {
  pinMode(pin_, INPUT_PULLUP);

  // Seed the state from the real pin so we don't report a phantom edge at boot.
  raw_ = stable_ = readRaw();
  rawChangedAt_ = millis();

  // If the button is already held at power-up, ignore that press entirely
  // (treat it as if its long press has already been handled).
  longFired_ = stable_;
}

Button::Event Button::update() {
  const uint32_t now = millis();
  const bool sample = readRaw();

  // 1. Any raw edge restarts the settle timer.
  if (sample != raw_) {
    raw_ = sample;
    rawChangedAt_ = now;
  }

  // 2. Accept the new level only once it has been stable for debounceMs.
  //    (Unsigned subtraction stays correct when millis() wraps after ~49 days.)
  if (raw_ != stable_ && now - rawChangedAt_ >= debounceMs_) {
    stable_ = raw_;

    if (stable_) {                 // press began
      pressedAt_ = now;
      longFired_ = false;
    } else if (!longFired_) {      // released before the long-press time
      return Event::ShortPress;
    }
  }

  // 3. Long press fires while still held, once per press.
  if (stable_ && !longFired_ && now - pressedAt_ >= longPressMs_) {
    longFired_ = true;
    return Event::LongPress;
  }

  return Event::None;
}
