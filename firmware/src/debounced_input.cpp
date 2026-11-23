// debounced_input.cpp - see debounced_input.h for the behaviour.

#include "debounced_input.h"

DebouncedInput::DebouncedInput(uint8_t pin, bool activeLow, bool internalPullup, uint32_t debounceMs)
    : pin_(pin), activeLow_(activeLow), internalPullup_(internalPullup), debounceMs_(debounceMs) {}

void DebouncedInput::begin() {
  pinMode(pin_, internalPullup_ ? INPUT_PULLUP : INPUT);

  // Start from the real pin level, so there's no phantom change at boot.
  raw_ = stable_ = readRaw();
  rawChangedAt_ = millis();
}

DebouncedInput::Edge DebouncedInput::update() {
  const uint32_t now = millis();
  const bool sample = readRaw();

  // 1. Any raw change restarts the settle timer.
  if (sample != raw_) {
    raw_ = sample;
    rawChangedAt_ = now;
  }

  // 2. Accept the new level once it has been steady for debounceMs.
  if (raw_ != stable_ && now - rawChangedAt_ >= debounceMs_) {
    stable_ = raw_;
    return stable_ ? Edge::Activated : Edge::Deactivated;
  }

  return Edge::None;
}

bool DebouncedInput::readRaw() const {
  const bool high = digitalRead(pin_) == HIGH;
  return activeLow_ ? !high : high;
}
