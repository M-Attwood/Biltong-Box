// Smart Biltong Box - Lesson 1d: the batch state machine
//
// Button:
//   READY      short = next profile, long = START
//   drying     long  = STOP (back to READY)
//   DONE       any press = back to READY
//   FAULT      long  = STOP
//
// Test keys (type in the Serial Monitor) - stand-ins until the real
// lid switch (lesson 3) and sensor faults (lesson 2+) exist:
//   p = pause / resume      f = trigger fault 3      c = clear fault

#include <Arduino.h>
#include "pins.h"
#include "button.h"
#include "status_leds.h"
#include "batch.h"

using Mode  = StatusLeds::Mode;
using Phase = Batch::Phase;

Button     button(PIN_BUTTON);
StatusLeds leds;
Batch      batch;

// ---------- Inputs ----------

void handleButton() {
  const Button::Event ev = button.update();
  if (ev == Button::Event::None) return;

  switch (batch.phase()) {
    case Phase::Ready:
      if (ev == Button::Event::ShortPress) batch.selectNextProfile();
      else                                 batch.start();
      break;

    case Phase::Done:
      batch.stop();   // any press acknowledges "done"
      break;

    default:          // drying, paused or fault: only a long press does anything
      if (ev == Button::Event::LongPress) batch.stop();
      break;
  }
}

void handleSerialKeys() {
  while (Serial.available() > 0) {
    switch (Serial.read()) {
      case 'p':
        if (batch.phase() == Phase::Paused) batch.resume();
        else                                batch.pause();
        break;
      case 'f': batch.fault(3);     break;
      case 'c': batch.clearFault(); break;
      default:  break;              // ignore anything else (including Enter)
    }
  }
}

// ---------- Outputs ----------

// Work out what every LED should be showing, from the batch state.
// Called every loop; that's fine because leds.set() only acts on changes.
void renderLeds() {
  const Phase shown = batch.displayPhase();

  // LED 1 green: on = powered, blinking = paused.
  leds.set(Led::Power, batch.phase() == Phase::Paused ? Mode::Blink : Mode::On);

  // LEDs 2-4 amber.
  constexpr Led AMBER[3] = { Led::Phase1, Led::Phase2, Led::Phase3 };
  if (shown == Phase::Ready) {
    // READY: show the chosen profile.
    const uint8_t sel = profileIndex(batch.profile());
    for (uint8_t i = 0; i < 3; i++) leds.set(AMBER[i], i == sel ? Mode::On : Mode::Off);
  } else {
    // Running: a progress bar. Finished phases solid, current phase blinking.
    uint8_t stage = 3;  // DONE = all three finished
    if      (shown == Phase::Drying1)   stage = 0;
    else if (shown == Phase::Drying2)   stage = 1;
    else if (shown == Phase::Finishing) stage = 2;

    for (uint8_t i = 0; i < 3; i++) {
      leds.set(AMBER[i], i < stage ? Mode::On : (i == stage ? Mode::Blink : Mode::Off));
    }
  }

  // LED 5 blue: done.
  leds.set(Led::Done, shown == Phase::Done ? Mode::On : Mode::Off);

  // LED 6 red: fault blink code.
  if (batch.phase() == Phase::Fault) leds.set(Led::Fault, Mode::Code, batch.faultCode());
  else                               leds.set(Led::Fault, Mode::Off);
}

// ---------- Main ----------

void setup() {
  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== Lesson 1d: batch state machine ===");
  Serial.println("Keys: p = pause/resume, f = fault, c = clear fault");

  leds.begin();
  button.begin();
  batch.begin();
}

void loop() {
  // 1. Inputs
  handleButton();
  handleSerialKeys();

  // 2. Logic
  batch.update();

  // 3. Outputs
  renderLeds();
  leds.update();
}
