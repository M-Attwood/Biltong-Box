// Smart Biltong Box - Lesson 2: temperature / humidity sensor (DHT11 for now)
//
// Button:
//   READY      short = next profile, long = START
//   drying     long  = STOP (back to READY)
//   DONE       any press = back to READY
//   FAULT      long  = STOP
//
// Sensor: a reading every 2 s is printed. If the sensor goes missing, the box
// goes to FAULT 1 (red LED flashes once); plug it back in and it recovers.
//
// Test key (type in the Serial Monitor) - stand-in until the real lid switch (lesson 3):
//   p = pause / resume

#include <Arduino.h>
#include "pins.h"
#include "faults.h"
#include "button.h"
#include "status_leds.h"
#include "climate_sensor.h"
#include "dht11.h"
#include "batch.h"

using Mode  = StatusLeds::Mode;
using Phase = Batch::Phase;

Button     button(PIN_BUTTON);
StatusLeds leds;
Batch      batch;

// The climate sensor. Everything below uses `climate`, which only knows it's
// "some ClimateSensor". To switch to the SHT31 later, change these two lines
// (and the begin() call in setup) - nothing else.
Dht11          dht11(PIN_DHT11);
ClimateSensor& climate = dht11;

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
  const bool missing = climate.status() == ClimateSensor::Status::Missing;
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
  Serial.println("\n=== Lesson 2: temperature / humidity (DHT11) ===");
  Serial.println("Keys: p = pause/resume");

  // For the SHT31 later, this becomes:
  //   Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);  sht31.begin(Wire);
  dht11.begin();

  leds.begin();
  button.begin();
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
