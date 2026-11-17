// heater.cpp - see heater.h for the behaviour.

#include "heater.h"
#include "config.h"

Heater::Heater(int pin) : pin_(pin) {}

void Heater::begin() {
  digitalWrite(pin_, LOW);   // set the level BEFORE making it an output, so it never blips on
  pinMode(pin_, OUTPUT);
  on_ = false;
  windowStartMs_ = millis();
}

void Heater::setPercent(uint8_t pct) {
  if (pct > HEATER_MAX_PCT) pct = HEATER_MAX_PCT;   // the test cap in config.h
  percent_ = pct;
}

void Heater::update(bool allowed) {
  allowed_ = allowed;
  const uint32_t now = millis();

  // Start a new 2-second window when the old one has run out.
  if (now - windowStartMs_ >= HEATER_WINDOW_MS) windowStartMs_ = now;

  // How long to be ON in this window: e.g. 30 % of 2000 ms = 600 ms.
  const uint32_t onMs = HEATER_WINDOW_MS * percent_ / 100;

  // ON only if allowed AND we're still inside the ON part of the window.
  drive(allowed && (now - windowStartMs_) < onMs);
}

void Heater::drive(bool on) {
  if (on == on_) return;            // no change: nothing to do
  digitalWrite(pin_, on ? HIGH : LOW);
  on_ = on;
}
