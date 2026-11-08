// status_leds.cpp - see status_leds.h for the behaviour.

#include "status_leds.h"
#include "pins.h"

namespace {
// Pin for each Led, in the same order as the Led enum.
constexpr uint8_t PINS[LED_COUNT] = {
  PIN_LED_POWER, PIN_LED_PHASE1, PIN_LED_PHASE2,
  PIN_LED_PHASE3, PIN_LED_DONE, PIN_LED_FAULT
};

constexpr uint32_t BLINK_HALF_MS = 500;   // Blink: on 500 ms, off 500 ms
constexpr uint32_t CODE_ON_MS    = 200;   // Code: each flash is lit for 200 ms...
constexpr uint32_t CODE_SLOT_MS  = 500;   // ...in a 500 ms slot
constexpr uint32_t CODE_GAP_MS   = 1500;  // dark gap after the last flash
}  // namespace

void StatusLeds::begin() {
  const uint32_t now = millis();
  for (uint8_t i = 0; i < LED_COUNT; i++) {
    ch_[i] = { PINS[i], Mode::Off, 0, now };
    pinMode(PINS[i], OUTPUT);
    digitalWrite(PINS[i], LOW);
  }
}

void StatusLeds::set(Led led, Mode mode, uint8_t code) {
  Channel& c = ch_[static_cast<uint8_t>(led)];

  // Only restart the timing if something actually changed. That way it's safe
  // to call set() every loop with the same values: the pattern won't keep
  // restarting.
  if (c.mode != mode || c.code != code) {
    c.mode  = mode;
    c.code  = code;
    c.since = millis();
  }
}

void StatusLeds::allOff() {
  for (Led led : { Led::Power, Led::Phase1, Led::Phase2, Led::Phase3, Led::Done, Led::Fault }) {
    set(led, Mode::Off);
  }
}

void StatusLeds::update() {
  const uint32_t now = millis();

  for (const Channel& c : ch_) {
    bool lit = false;
    switch (c.mode) {
      case Mode::Off:   lit = false;                             break;
      case Mode::On:    lit = true;                              break;
      case Mode::Blink: lit = blinkLevel(now);                   break;
      case Mode::Code:  lit = codeLevel(now - c.since, c.code);  break;
    }
    digitalWrite(c.pin, lit ? HIGH : LOW);
  }
}

// Blink is worked out from the clock itself, so every blinking LED is in sync.
bool StatusLeds::blinkLevel(uint32_t now) {
  return (now / BLINK_HALF_MS) % 2 == 0;
}

// Example, code = 3:   ■□□ ■□□ ■□□ □□□□□□   (then repeat)
//                      500 500 500  1500 ms
bool StatusLeds::codeLevel(uint32_t elapsed, uint8_t code) {
  if (code == 0) return false;

  const uint32_t flashesMs = code * CODE_SLOT_MS;
  const uint32_t t = elapsed % (flashesMs + CODE_GAP_MS);  // position within one cycle

  if (t >= flashesMs) return false;                         // in the gap
  return (t % CODE_SLOT_MS) < CODE_ON_MS;                   // lit at the start of each slot
}
