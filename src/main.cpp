// Smart Biltong Box - Lesson 3: lid and tray switches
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
// Lid / tray: lid off (or tray out) during drying -> PAUSED (green blinks).
// Everything closed again -> carries on where it left off.
//
// Saving: the batch is saved to flash; after a power cut or reboot it resumes.
// Watchdog: if loop() freezes for 5 s, the chip reboots itself.
// Logging: every batch is recorded to a CSV file in flash (a row a minute).
//
// Keys (type in the Serial Monitor):
//   l = list the log files      d = dump the current batch's log
//   h = HANG the loop on purpose, to prove the watchdog reboots the board

#include <Arduino.h>
#include "pins.h"
#include "config.h"
#include "faults.h"
#include "button.h"
#include "debounced_input.h"
#include "status_leds.h"
#include "climate_sensor.h"
#include "dht11.h"
#include "batch.h"
#include "batch_store.h"
#include "batch_log.h"
#include "watchdog.h"

using Mode  = StatusLeds::Mode;
using Phase = Batch::Phase;
using Edge  = DebouncedInput::Edge;

Button     button(PIN_BUTTON);
StatusLeds leds;
Batch      batch;
BatchStore store;
BatchLog   batchLog;

// Reed switches. "Active" = magnet present = lid ON / tray IN.
// No internal pull-up: GPIO 36/39 don't have one; the module's resistor does the job.
DebouncedInput lidSwitch (PIN_LID_SWITCH,  LID_SWITCH_ACTIVE_LOW,  false, REED_DEBOUNCE_MS);
DebouncedInput traySwitch(PIN_TRAY_SWITCH, TRAY_SWITCH_ACTIVE_LOW, false, REED_DEBOUNCE_MS);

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
      case 'l': batchLog.listFiles();   break;
      case 'd': batchLog.dumpCurrent(); break;
      case 'h':
        Serial.println("TEST: hanging the loop - the watchdog should reboot in 5 s...");
        while (true) {}   // never returns, never feeds the watchdog
      default: break;
    }
  }
}

// Log a switch change, e.g. "Lid: OFF".
void logEdge(const char* what, Edge edge, const char* activeWord, const char* inactiveWord) {
  if (edge == Edge::Activated)   Serial.printf("%s: %s\n", what, activeWord);
  if (edge == Edge::Deactivated) Serial.printf("%s: %s\n", what, inactiveWord);
}

void handleEnclosure() {
  logEdge("Lid", lidSwitch.update(), "ON", "OFF");
  if (TRAY_SWITCH_FITTED) logEdge("Tray", traySwitch.update(), "IN", "OUT");

  // When the tray switch isn't fitted, the tray counts as "in".
  const bool lidOff  = !lidSwitch.active();
  const bool trayOut = TRAY_SWITCH_FITTED && !traySwitch.active();
  const bool open    = lidOff || trayOut;

  // Pause follows the box: open while drying -> pause; all closed -> resume.
  if (open && Batch::isDrying(batch.phase()))       batch.pause();
  else if (!open && batch.phase() == Phase::Paused) batch.resume();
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
  // Outputs to a safe state FIRST (later: heater off here, before anything else).
  leds.begin();

  Serial.begin(115200);
  delay(1500);
  Serial.println("\n=== Step 8 (part 1): saving + watchdog ===");
  Serial.printf("Last restart: %s\n", Watchdog::lastResetReason());
  Serial.println("Keys: h = hang the loop (watchdog test)");

  // For the SHT31 later, this becomes:
  //   Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);  sht31.begin(Wire);
  dht11.begin();

  lidSwitch.begin();
  Serial.printf("Lid: %s\n", lidSwitch.active() ? "ON" : "OFF");
  if (TRAY_SWITCH_FITTED) {
    traySwitch.begin();
    Serial.printf("Tray: %s\n", traySwitch.active() ? "IN" : "OUT");
  } else {
    Serial.println("Tray: switch not fitted (assumed IN)");
  }

  button.begin();
  batch.begin();

  // Power-cut resume: load the last saved batch, if there is one.
  store.begin();
  Batch::Snapshot saved;
  if (store.load(saved)) batch.restore(saved);

  batchLog.begin();   // first ever boot formats the flash area: a few seconds, once

  // Start the watchdog LAST, so the slow start-up above can't trip it.
  Watchdog::begin(WATCHDOG_TIMEOUT_S);
}

void loop() {
  Watchdog::feed();   // "still alive" - must happen at least every 5 s

  // 1. Inputs
  handleButton();
  handleSerialKeys();
  handleEnclosure();
  handleClimateSensor();

  // 2. Logic
  batch.update();

  // 3. Outputs
  renderLeds();
  leds.update();
  store.update(batch);   // saves to flash only when something changed

  // 4. Records
  LogValues values;
  values.tempC = climate.temperatureC();   // NAN if the sensor is missing -> empty cell
  values.rh    = climate.humidity();
  batchLog.update(batch, values);
}
