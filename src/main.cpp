// Smart Biltong Box - Lesson 2: temperature / humidity sensor (SHT31)
//
// Button:
//   READY      short = next profile, long = START
//   drying     long  = STOP (back to READY)
//   DONE       any press = back to READY
//   FAULT      long  = STOP
//
// Sensor: a reading every 2 s is printed. If the SHT31 goes missing, the box
// goes to FAULT 1 (red LED flashes once); plug it back in and it recovers.
//
// Test key (type in the Serial Monitor) - stand-in until the real lid switch (lesson 3):
//   p = pause / resume

#include <Arduino.h>
#include <Wire.h>
#include "pins.h"
#include "faults.h"
#include "button.h"
#include "status_leds.h"
#include "sht31.h"
#include "batch.h"

using Mode  = StatusLeds::Mode;
using Phase = Batch::Phase;

Button     button(PIN_BUTTON);
StatusLeds leds;
Sht31      climate;   // address 0x44, a reading every 2 s (defaults)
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
      default:  break;              // ignore anything else (including Enter)
    }
  }
}

void handleClimateSensor() {
  if (climate.update()) {
    Serial.printf("Box: %5.2f C   %5.1f %%RH\n", climate.temperatureC(), climate.humidity());
  }

  // The fault follows the sensor's health: raise it when the sensor goes
  // missing, clear it when it comes back. STARTING (just booted) is neither.
  const bool missing = climate.status() == Sht31::Status::Missing;
  const bool ourFaultActive =
      batch.phase() == Phase::Fault && batch.faultCode() == FAULT_TEMP_SENSOR;

  if (missing && !ourFaultActive)      batch.fault(FAULT_TEMP_SENSOR);
  else if (!missing && ourFaultActive) batch.clearFault();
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
  Serial.println("\n=== Lesson 2: SHT31 temperature / humidity ===");
  Serial.println("Keys: p = pause/resume");

  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);   // I2C at 100 kHz ("standard mode")

  leds.begin();
  button.begin();
  climate.begin(Wire);
  batch.begin();
}

void loop() {
  // 1. Inputs
  handleButton();
  handleSerialKeys();
  handleClimateSensor();

  // 2. Logic
  batch.update();

  // 3. Outputs
  renderLeds();
  leds.update();
}
