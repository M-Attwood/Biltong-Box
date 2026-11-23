// Smart Biltong Box - Step 7: automatic control (the "brain")
//
// AUTO / MANUAL: the box boots in AUTO - ClimateControl sets the heater and fan
// from the batch phase (READY = both off). Any fan or heater key switches to
// MANUAL first, then does what it always did. 'a' = back to AUTO. During a batch,
// MANUAL goes back to AUTO by itself 1 h after the last manual key. The safety
// interlocks below apply in BOTH modes.
//
// Scale: weight printed with the climate line. First time: EMPTY rack -> 'z'
// (zero), then a known mass on the rack -> 'c' (calibrate). Both are saved.
//
// Button ("short = look, long = act"):
//   READY      short = next profile,  long = START: empty rack -> short press (zero),
//              hang the meat -> short press (start weight); each waits until still.
//              No usable scale -> starts at once, on time.
//   drying     short = next screen,   long = STOP (back to READY)
//   DONE       short = next screen,   long = back to READY
//   PAUSED / FAULT: as drying
//
// Screen (0.91" OLED, upright): 4 screens - Main, Heat + fan, Weight, Alerts.
// Jumps to Alerts on a fault or a new warning; back to Main 30 s after a press.
//
// Tuning tests (test_run.h), no laptop needed: 5 quick presses in READY ->
// TEST menu (short = next, long = go). A test survives power cuts and a
// USB <-> buck swap; a long press stops it. When it's finished the screen says
// so until a button press. Then plug in USB and fetch the log ('g').
//
// While drying, AUTO runs a PI loop on temperature (heater) and steps the fan to
// keep humidity in the phase's band. If a target is out of reach it warns
// (!TEMP_LOW etc. on the status line, and in the log) instead of pushing harder.
//
// Phases end by weight (Progress): the start weight is taken ~3 min after START;
// Drying 1 lasts 12 h, Drying 2 ends at 80 % of the profile's target loss,
// Finishing at the full target. No scale -> Drying 2 / Finishing run on time.
//
// Sensor (SHT41 on I2C): a reading every 2 s is printed, with the fan's speed.
// If the sensor goes missing -> FAULT 1 (red LED flashes once); it recovers by itself.
//
// Fan: off at boot (READY, AUTO). Its RPM is measured every second. If it's asked to spin
// but doesn't -> FAULT 2 (red LED flashes twice); it recovers when it spins again.
//
// Heater: starts at 0 %. '+' / '-' change it in 10 % steps, up to 100 %. High heat
// is time-limited (config.h): above 80 % for 10 min at most, above 60 % for 30 min
// at most, then it's held lower while it recovers. It only runs while ALL the interlocks are happy: sensor
// OK, air below 35 C, fan proven spinning, door shut, no fault. Air at 35 C or more ->
// FAULT 3 (three red flashes) until it cools below 33 C.
//
// Door: opened during drying -> PAUSED (green blinks). Shut again -> carries on
// where it left off. 3 quick presses of the button switch the door switch on/off
// (all LEDs: solid = on, blinking = off; saved). Every Serial line shows the door.
//
// Saving: the batch is saved to flash; after a power cut or reboot it resumes.
// Watchdog: if loop() freezes for 5 s, the chip reboots itself.
// Logging: every batch is recorded to a CSV file in flash (a row a minute).
//
// Keys (type in the Serial Monitor):
//   l = list the log files      d = dump the current batch's log
//   h = HANG the loop on purpose, to prove the watchdog reboots the board
//   a   = AUTO (the fan and heater keys below switch to MANUAL)
//   p   = control debug: print every heater PI step (10 s) and fan humidity step (2 min)
//   s   = bench speed-up: the batch clock runs x360 (1 h = 10 s). Off at every boot
//   u   = heat test (heater 20 % up to the cap, 1 min a step)   q = quick test (30 min)
//   i   = tune test (3 h)   v = check test (2.75 h)   (each: start, or stop it)   g = send the last test log
//   R R = RESET (capital R, twice within 3 s): forget the saved batch and test, back to READY
//   0-9 = fan speed 0-90 %      f = fan 100 %      t = tach debug (raw vs clean rpm)
//   +   = heater up 10 %        -  = heater down 10 %   x = heater OFF
//   z   = scale zero (EMPTY rack)   c = calibrate (known mass on)   w = scale raw view
//   n   = Wi-Fi status: network, IP address, biltong.local, signal, clock, phone messages, cloud
//   m   = send a test message to your phone (ntfy)

#include <Arduino.h>
#include <Wire.h>
#include <Preferences.h>
#include "pins.h"
#include "config.h"
#include "faults.h"
#include "button.h"
#include "debounced_input.h"
#include "status_leds.h"
#include "climate_sensor.h"
#include "sht41.h"
#include "fan.h"
#include "heater.h"
#include "scale.h"
#include "batch.h"
#include "batch_store.h"
#include "batch_log.h"
#include "watchdog.h"
#include "climate_control.h"
#include "warnings.h"
#include "progress.h"
#include "recipe.h"
#include "display.h"
#include "test_run.h"
#include "still_detector.h"
#include "wifi_link.h"
#include "ntfy.h"
#include "alerts.h"
#include "web_dashboard.h"
#include "settings.h"
#include "secret_store.h"
#include "ota.h"
#include "cloud_link.h"

using Mode  = StatusLeds::Mode;
using Phase = Batch::Phase;
using Edge  = DebouncedInput::Edge;

Button     button(PIN_BUTTON);
StatusLeds leds;
Batch      batch;
BatchStore store;
BatchLog   batchLog;

// The door reed switch. "Active" = magnet present = door SHUT.
// No internal pull-up: GPIO 36 doesn't have one; the module's resistor does the job.
DebouncedInput doorSwitch(PIN_DOOR_SWITCH, DOOR_SWITCH_ACTIVE_LOW, false, REED_DEBOUNCE_MS);

// Is the door switch IN USE? 3 quick presses of the button turn it on/off, and
// the choice is saved in flash. Off = the reed is still read and shown, but the
// door always counts as shut (no pause, no "door open" interlock).
Preferences doorPrefs;                 // the door switch setting: namespace "biltongset"
bool        doorSwitchOn = DOOR_SWITCH_FITTED;
uint32_t    doorFlashMs  = 0;          // when the LEDs started showing a toggle
bool        doorFlashing = false;

// The door, as words: "SHUT" / "OPEN", or lower case "(ignored)" when the switch is off.
const char* doorText() {
  if (doorSwitchOn) return doorSwitch.active() ? "SHUT" : "OPEN";
  return doorSwitch.active() ? "shut (ignored)" : "open (ignored)";
}

// The climate sensor. Everything below uses `climate`, which only knows it's
// "some ClimateSensor". Swapping the DHT11 for the SHT41 was just these two
// lines and the begin() call in setup() - the payoff of the base class.
Sht41          sht41;
ClimateSensor& climate = sht41;

Fan  fan(PIN_FAN_PWM, PIN_FAN_TACH, FAN_PWM_CHANNEL, FAN_TACH_TIMER);
bool tachDebug = false;   // 't' key: also show the raw (unfiltered) tach count

Heater heater(PIN_HEATER);
bool   overTemp = false;   // box air at or above MAX_AIR_C (with hysteresis)

Scale scale(PIN_HX_SCK, PIN_HX_DOUT);
bool  scaleDebug = false;  // 'w' key: also show the scale's raw averaged reading

Progress progress;         // weight loss -> when each phase is finished
Display  display;          // the 0.91" OLED
WifiLink wifi;             // home Wi-Fi, biltong.local and the clock (step 13)
Ntfy        ntfy;          // sends phone messages in the background (step 14)
PhoneAlerts alerts;        // decides which messages to send
WebDashboard dashboard;    // the web page at http://biltong.local (step 15)
Ota          ota;          // firmware updates from GitHub, with rollback (v1.2.0)
CloudLink    cloud;        // the remote dashboard, through an MQTT broker (v1.2.0)

// Who drives the heater and fan: the brain (AUTO), the Serial keys (MANUAL),
// or a scripted tuning test (TEST - see test_run.h).
ClimateControl control;
TestRun        testRun;
enum class ControlMode : uint8_t { Auto, Manual, Test };
ControlMode controlMode     = ControlMode::Auto;   // AUTO after a boot / power cut (TEST if a test resumes)
uint32_t    lastManualKeyMs = 0;                   // for the 1 h time-out back to AUTO

// The test menu: 5 quick presses in READY - no laptop needed.
bool    testMenu   = false;
// The menu, top to bottom (display.cpp draws the same list).
constexpr TestRun::Program MENU_PROGRAMS[] = {
  TestRun::Program::Heat, TestRun::Program::Quick, TestRun::Program::Tune, TestRun::Program::Check,
};
constexpr uint8_t MENU_ITEMS = 5;        // the 4 programs + "back"
uint8_t menuChoice = 0;

// Every active warning: the climate ones (bits 0-4) and NO_WEIGHT (bit 5).
// "|" (OR) merges the two bytes bit by bit.
uint16_t allWarnings() { return control.warnings() | progress.warnings(); }

// Everything the phone-message rules look at (alerts.h), in one struct.
AlertInputs alertInputs() {
  AlertInputs in;
  in.phase       = batch.phase();
  in.dryingPhase = batch.displayPhase();
  in.profile     = batch.profile();
  in.faultCode   = batch.faultCode();
  in.lossPct     = progress.lossPct();
  in.startG      = batch.startWeightG();
  in.batchHours  = batch.batchMs() / 3600000.0f;
  in.tempC       = climate.temperatureC();
  in.rh          = climate.humidity();
  in.warnings    = allWarnings();
  return in;
}

const char* modeName() {
  switch (controlMode) {
    case ControlMode::Auto:   return "AUTO";
    case ControlMode::Manual: return "MANUAL";
    case ControlMode::Test:   return "TEST";
  }
  return "?";
}

// ---------- The two-press start (robust weighing) ----------
//
//   READY --long press--> EMPTY  "empty the rack, then press"
//                           | short press
//                         ZEROING (waits until still) -> zero := the empty rack
//                           |
//                         HANG   "hang the meat, then press"
//                           | short press
//                         WEIGHING (waits until still) -> start weight -> DRYING 1
//   A long press cancels. No usable scale -> starts straight away, on time.
//   Not still after START_STILL_TIMEOUT_MS (a creeping mount)? ZEROING / WEIGHING
//   become ZERO_STUCK / WEIGH_STUCK: it keeps waiting (still = carries on as
//   normal), but now a short press = use the reading anyway (a start weight
//   taken like that is less sure - integrity counts its spread) and a long
//   press = start now, on TIME.

enum class StartFlow : uint8_t { Off, Empty, Zeroing, Hang, Weighing, ZeroStuck, WeighStuck };
StartFlow     startFlow = StartFlow::Off;
StillDetector still;
uint32_t      lastStillSampleMs = 0;
uint32_t      stillWaitStartMs  = 0;   // when ZEROING / WEIGHING began (millis)

bool scaleUsable() { return scale.status() == Scale::Status::Ok && scale.calibrated(); }
bool zeroing()     { return startFlow == StartFlow::Zeroing  || startFlow == StartFlow::ZeroStuck; }
bool weighing()    { return startFlow == StartFlow::Weighing || startFlow == StartFlow::WeighStuck; }

// The start's step, and what it's waiting for - for the Under the hood page.
const char* startStepName() {
  switch (startFlow) {
    case StartFlow::Off:        return "-";
    case StartFlow::Empty:      return "EMPTY";
    case StartFlow::Zeroing:    return "ZEROING";
    case StartFlow::Hang:       return "HANG";
    case StartFlow::Weighing:   return "WEIGHING";
    case StartFlow::ZeroStuck:  return "ZERO STUCK";
    case StartFlow::WeighStuck: return "WEIGH STUCK";
  }
  return "?";
}
const char* startStepPrompt() {
  switch (startFlow) {
    case StartFlow::Empty:      return "take everything off the rack, then a short press";
    case StartFlow::Zeroing:    return "zeroing: the reading must stay still for a minute";
    case StartFlow::Hang:       return "hang the meat, then a short press";
    case StartFlow::Weighing:   return "weighing: the reading must stay still for a minute";
    case StartFlow::ZeroStuck:
    case StartFlow::WeighStuck: return "not steady: short press = use it anyway, long press = start on time";
    default:                    return "";
  }
}

// Start waiting for a still reading (ZEROING or WEIGHING), with a fresh detector.
void beginStillWait(StartFlow next) {
  still.reset();
  stillWaitStartMs = millis();
  startFlow        = next;
}

void startOnTime() {
  startFlow = StartFlow::Off;
  Serial.println("START: starting now, without a start weight - this batch will finish on TIME");
  batch.start();
}

// The empty rack's reading becomes the new zero.
void finishZeroing(float g) {
  scale.shiftZero(g);
  Serial.printf("START: zeroed (the empty rack read %+.1f g by the old zero). Hang the meat, then a SHORT press\n", g);
  startFlow = StartFlow::Hang;
}

// The meat's reading becomes the start weight. uncG = +- how sure it is.
void finishWeighing(float g, float uncG) {
  if (g < START_WEIGHT_MIN_G) {
    Serial.printf("START: only %.0f g on the rack - hang the meat, then a SHORT press\n", g);
    startFlow = StartFlow::Hang;
    return;
  }
  startFlow = StartFlow::Off;
  batch.start();
  const float tempC = climate.temperatureC();   // for the scale's temperature correction (progress.h)
  batch.setStartWeight(g, tempC);               // saved straight away (BatchStore sees it change)
  batch.weighTotals().startUncG = uncG;         // integrity starts from this
  const float goal = profileLoss(batch.profile());
  Serial.printf("START: start weight %.0f g (+-%.1f) at %.1f C. Goal %.0f %% lost = done at about %.0f g\n",
                g, uncG, tempC, goal, g * (1.0f - goal / 100.0f));
}

void beginStartFlow() {
  if (!scaleUsable()) {
    Serial.println("START: no usable scale - starting now; this batch will finish on TIME");
    batch.start();
    return;
  }
  startFlow = StartFlow::Empty;
  Serial.println("START: take everything off the rack, then a SHORT press (long press = cancel)");
}

void handleStartFlow() {
  if (startFlow == StartFlow::Off) return;
  if (batch.phase() != Phase::Ready) {      // e.g. a fault came up: abandon the start
    startFlow = StartFlow::Off;
    return;
  }
  if (!scaleUsable()) {
    Serial.println("START: the scale went missing - start cancelled");
    startFlow = StartFlow::Off;
    return;
  }
  if (!zeroing() && !weighing()) return;   // waiting for a press

  // Feed the still detector once a second; act once the reading is still.
  const uint32_t now = millis();
  if (now - lastStillSampleMs < 1000) return;
  lastStillSampleMs = now;
  still.add(scale.grams(), now);

  if (still.still()) {
    if (zeroing()) finishZeroing(still.value());
    else           finishWeighing(still.value(), SCALE_STILL_TOL_G / 2.0f);
    return;
  }

  // Not still yet. After START_STILL_TIMEOUT_MS, offer a way out (once).
  const bool stuck = startFlow == StartFlow::ZeroStuck || startFlow == StartFlow::WeighStuck;
  if (!stuck && now - stillWaitStartMs >= START_STILL_TIMEOUT_MS) {
    startFlow = zeroing() ? StartFlow::ZeroStuck : StartFlow::WeighStuck;
    Serial.printf("START: not steady after %lu min - the last minute moved %.1f g (a creeping mount?)\n",
                  static_cast<unsigned long>(START_STILL_TIMEOUT_MS / 60000UL), still.spread());
    Serial.println("START: still waiting. SHORT press = use the reading anyway, LONG press = start on TIME");
  }
}

// ---------- Auto / manual / test ----------

// Start a test: only from READY (no batch running) and with no test running.
void startTest(TestRun::Program p) {
  if (batch.phase() != Phase::Ready) {
    Serial.println("TEST: only from READY - stop the batch first");
    return;
  }
  if (testRun.running()) return;
  if (!testRun.start(p)) return;
  controlMode = ControlMode::Test;
  display.showMain();
  Serial.println("Mode: TEST. Stop it: the same key again, any fan/heater key, 'a', or a long press");
}

// Abandon a running test. The caller says which mode comes next.
void stopTest(const char* why) {
  if (controlMode != ControlMode::Test) return;
  testRun.stop(why);
  controlMode = ControlMode::Auto;
}

// A fan or heater key was pressed. The first one switches to MANUAL; the outputs
// stay exactly as they are (the key then changes the one it's for).
void enterManual() {
  lastManualKeyMs = millis();   // every manual key restarts the 1 h time-out
  if (controlMode == ControlMode::Manual) return;
  stopTest("manual key");
  controlMode = ControlMode::Manual;
  Serial.println("Mode: MANUAL - your keys drive the fan and heater ('a' = back to AUTO)");
}

// Back to AUTO. Nothing jumps: all through MANUAL, handleControl() kept the
// brain in step with your settings, so it carries on from exactly there.
void enterAuto(const char* why) {
  if (controlMode == ControlMode::Auto) return;
  stopTest(why);
  controlMode = ControlMode::Auto;
  Serial.printf("Mode: AUTO (%s)\n", why);
}

// 'R' twice: forget the saved batch and test, and go back to a fresh READY.
// (Unplugging resumes them ON PURPOSE - a power cut mustn't ruin a batch -
// so this is the deliberate way to start clean.) Keeps the scale calibration,
// the profile choice and the log files.
void resetToReady() {
  testMenu  = false;
  startFlow = StartFlow::Off;
  testRun.forget();                // stops a running test, wipes its saved place
  controlMode = ControlMode::Auto;
  batch.setSpeed(1);
  batch.stop();                    // any phase -> READY; BatchStore saves READY straight away
  display.showMain();
  Serial.println("RESET: saved batch and test forgotten - READY (scale calibration, profile and logs kept)");
}

// During a batch, don't let a forgotten MANUAL run for days.
void handleModeTimeout() {
  if (controlMode != ControlMode::Manual) return;
  const bool batchRunning = Batch::isDrying(batch.displayPhase());   // includes PAUSED / FAULT
  if (batchRunning && millis() - lastManualKeyMs >= MANUAL_TIMEOUT_MS) {
    enterAuto("1 h since the last manual key, during a batch");
  }
}

// ---------- Inputs ----------

// ---- Quick presses: a "burst" is short presses each within MENU_TAP_GAP_MS ----
//   5 in READY      -> the test menu, straight away on the 5th
//   exactly 3       -> door switch on/off, once the burst is over (no press for
//                      MENU_TAP_GAP_MS), so the first 3 of 5 never count as 3
struct TapBurst {
  uint8_t  count         = 0;
  uint32_t lastMs        = 0;
  Profile  profileBefore = Profile::Medium;   // READY: the profile before the taps changed it
};
TapBurst taps;

// Call on every short press in normal use. Returns how many taps so far.
uint8_t countTap() {
  const uint32_t now = millis();
  if (taps.count == 0 || now - taps.lastMs > MENU_TAP_GAP_MS) {
    taps.count         = 0;                  // too slow: this press starts a new burst
    taps.profileBefore = batch.profile();
  }
  taps.count++;
  taps.lastMs = now;
  return taps.count;
}

// Once a burst is over: how many taps it had (just once; 0 = none, or not over yet).
uint8_t tapBurstOver() {
  if (taps.count == 0 || millis() - taps.lastMs <= MENU_TAP_GAP_MS) return 0;
  const uint8_t n = taps.count;
  taps.count = 0;
  return n;
}

// Door switch on or off: from 3 quick presses, or the Under the hood page.
void setDoorSwitch(bool on) {
  doorSwitchOn = on;
  doorPrefs.putBool("doorOn", doorSwitchOn);          // remembered through restarts and power cuts
  doorFlashMs  = millis();                           // renderLeds() shows it for a moment
  doorFlashing = true;
  Serial.printf("Door switch: %s - door %s (3 quick presses to turn it %s)\n",
                doorSwitchOn ? "ON - opening the door pauses the batch and blocks the heater"
                             : "OFF - the door is ignored (counts as shut)",
                doorSwitch.active() ? "SHUT" : "OPEN", doorSwitchOn ? "off" : "on");
}

void toggleDoorSwitch() {
  if (batch.phase() == Phase::Ready) batch.selectProfile(taps.profileBefore);   // the taps weren't for the profile
  setDoorSwitch(!doorSwitchOn);
}

void handleButton() {
  // The menu closes itself if it's left alone.
  static uint32_t menuTouchMs = 0;
  if (testMenu && millis() - menuTouchMs >= MENU_TIMEOUT_MS) {
    testMenu = false;
    Serial.println("TEST menu: closed (30 s untouched)");
    display.showMain();
  }

  // A burst of exactly 3 quick presses has just ended: door switch on/off.
  if (tapBurstOver() == DOOR_TOGGLE_TAPS) toggleDoorSwitch();

  const Button::Event ev = button.update();
  if (ev == Button::Event::None) return;
  const bool shortPress = (ev == Button::Event::ShortPress);

  // 1. The test menu (opened by 5 quick presses in READY):
  //    short = next choice, long = do it.
  if (testMenu) {
    menuTouchMs = millis();
    if (shortPress) {
      menuChoice = (menuChoice + 1) % MENU_ITEMS;
    } else {
      testMenu = false;
      if (menuChoice < MENU_ITEMS - 1) startTest(MENU_PROGRAMS[menuChoice]);
      else                             Serial.println("TEST menu: back");
    }
    display.showMain();
    return;
  }

  // 2. A finished test is on the screen: any press clears the message (and does nothing else).
  if (testRun.state() == TestRun::State::Finished) {
    testRun.acknowledge();
    display.showMain();
    return;
  }

  // 3. A test is running: short = next screen, long = stop it.
  if (testRun.running()) {
    if (shortPress) {
      display.nextScreen();
    } else {
      stopTest("long press");
      Serial.println("Mode: AUTO");
    }
    return;
  }

  // 4. The two-press start is under way: short = next step, long = cancel.
  //    Stuck (never still): short = use the reading anyway, long = start on time.
  if (startFlow != StartFlow::Off) {
    const bool stuck = startFlow == StartFlow::ZeroStuck || startFlow == StartFlow::WeighStuck;
    if (!shortPress) {
      if (stuck) {
        startOnTime();
      } else {
        startFlow = StartFlow::Off;
        Serial.println("START: cancelled");
      }
    } else if (startFlow == StartFlow::Empty) {
      beginStillWait(StartFlow::Zeroing);
      Serial.println("START: zeroing - keep the rack still...");
    } else if (startFlow == StartFlow::Hang) {
      beginStillWait(StartFlow::Weighing);
      Serial.println("START: weighing - close the door, keep it still...");
    } else if (startFlow == StartFlow::ZeroStuck) {
      Serial.println("START: using the zero anyway");
      finishZeroing(still.value());
    } else if (startFlow == StartFlow::WeighStuck) {
      // Less sure than a still reading: +- half of how far the last minute moved.
      const float uncG = max(SCALE_STILL_TOL_G, still.spread()) / 2.0f;
      Serial.println("START: using the start weight anyway");
      finishWeighing(still.value(), uncG);
    }
    display.showMain();
    return;
  }

  // 5. Normal use. Short = look, long = act.
  if (batch.phase() == Phase::Ready) {
    if (shortPress) {
      if (countTap() == MENU_TAPS) {      // the 5th quick press: open the test menu
        taps.count = 0;                   // the burst is used up
        batch.selectProfile(taps.profileBefore);   // the taps were for the menu, not the profile
        testMenu    = true;
        menuChoice  = 0;
        menuTouchMs = millis();
        Serial.println("TEST menu: short press = next choice, long press = go");
      } else {
        batch.selectNextProfile();        // a normal press: next profile, straight away
      }
    } else {
      beginStartFlow();                   // the two-press start (or straight away with no scale)
    }
    display.showMain();   // show the new profile, the menu, or the start
    return;
  }

  // Drying, PAUSED, FAULT or DONE. (3 quick presses also toggle the door switch.)
  if (ev == Button::Event::ShortPress) { countTap(); display.nextScreen(); }
  else                                 batch.stop();   // STOP, or clear DONE
}

void handleSerialKeys() {
  while (Serial.available() > 0) {
    const int key = Serial.read();

    // Digits set the fan speed. A key arrives as its character code, and the
    // codes for '0'..'9' are in order, so '7' - '0' = 7.
    if (key >= '0' && key <= '9') {
      enterManual();
      const uint8_t pct = static_cast<uint8_t>((key - '0') * 10);
      fan.setPercent(pct);
      Serial.printf("Fan: set to %u %%\n", pct);
      continue;
    }

    // The fan and heater keys take over from the brain: MANUAL first.
    if (key == 'f' || key == '+' || key == '=' || key == '-' || key == 'x') enterManual();

    switch (key) {
      case 'a':
        if (controlMode == ControlMode::Auto) Serial.println("Mode: already AUTO");
        else                                  enterAuto("'a' pressed");
        break;
      case 's':
        batch.setSpeed(batch.speed() == 1 ? BATCH_FAST_SPEED : 1);
        if (batch.speed() == 1) Serial.println("Batch clock: real time");
        else Serial.printf("Batch clock: x%u - 1 h of batch time every %.0f s (BENCH TEST ONLY, back to x1 at reboot)\n",
                           batch.speed(), 3600.0f / batch.speed());
        break;
      case 'p':
        control.setDebug(!control.debug());
        Serial.printf("Control debug %s\n", control.debug() ? "ON (every PI step, 10 s, and fan step, 2 min, while drying)" : "OFF");
        break;
      case 'u':   // heat (step-up) test: start, or stop it if it's running
      case 'i':   // tune test: the same
      case 'v':   // check test: the same
      case 'q':   // quick test: the same
        if (controlMode == ControlMode::Test) {
          stopTest("key pressed");
          Serial.println("Mode: AUTO");
        } else {
          startTest(key == 'u' ? TestRun::Program::Heat
                  : key == 'i' ? TestRun::Program::Tune
                  : key == 'v' ? TestRun::Program::Check
                               : TestRun::Program::Quick);
        }
        break;
      case 'g':
        // Printing a 300 KB log takes ~30 s, and loop() is stuck in it all that
        // time - so only when nothing is running. The heater goes OFF first.
        if (testRun.running() || Batch::isDrying(batch.displayPhase())) {
          Serial.println("Test log: not while a test or batch is running");
        } else {
          heater.update(false);
          testRun.dumpLatestLog();
        }
        break;
      case 'R': {
        // Two R's within RESET_CONFIRM_MS: one stray key can't wipe a batch.
        static uint32_t firstRMs = 0;   // static: remembered between calls
        const uint32_t now = millis();
        if (firstRMs != 0 && now - firstRMs <= RESET_CONFIRM_MS) {
          firstRMs = 0;
          resetToReady();
        } else {
          firstRMs = now;
          Serial.println("RESET? Type R again within 3 s: forgets the saved batch and test, back to READY");
        }
        break;
      }
      case 'l': batchLog.listFiles();   break;
      case 'd':
        heater.update(false);   // the dump blocks loop() for a while: heater OFF first
        batchLog.dumpCurrent();
        break;
      case 'f':
        fan.setPercent(100);
        Serial.println("Fan: set to 100 %");
        break;
      case 't':
        tachDebug = !tachDebug;
        Serial.printf("Tach debug %s\n", tachDebug ? "ON (raw = every edge, noise included)" : "OFF");
        break;
      case '+':
      case '=':   // same key as '+' without Shift
        heater.setPercent(heater.percent() + HEATER_KEY_STEP_PCT);
        Serial.printf("Heater: set to %u %% (allowed right now: up to %u %%)\n", heater.percent(), heater.limitPct());
        break;
      case '-':
        heater.setPercent(heater.percent() >= HEATER_KEY_STEP_PCT ? heater.percent() - HEATER_KEY_STEP_PCT : 0);
        Serial.printf("Heater: set to %u %%\n", heater.percent());
        break;
      case 'x':
        heater.setPercent(0);
        Serial.println("Heater: OFF");
        break;
      case 'z':
        if (scale.tare()) Serial.println("Scale: zeroed (saved). Now put the known mass on and press 'c'");
        else              Serial.println("Scale: can't zero yet - wait for a second of good readings");
        break;
      case 'c':
        if (scale.calibrate(SCALE_CAL_MASS_G))
          Serial.printf("Scale: calibrated to %.0f g (saved)\n", SCALE_CAL_MASS_G);
        else
          Serial.println("Scale: calibration failed - zero with the rack EMPTY ('z') first, "
                         "then put the known mass on and wait 2 s");
        break;
      case 'w':
        scaleDebug = !scaleDebug;
        Serial.printf("Scale raw view %s\n", scaleDebug ? "ON" : "OFF");
        break;
      case 'n':
        wifi.printStatus();
        ntfy.printStatus();
        Serial.printf("Cloud: %s%s%s - %u sent, %u received\n", cloud.stateText(),
                      cloud.errorText()[0] ? " - last problem: " : "", cloud.errorText(),
                      static_cast<unsigned>(cloud.sent()), static_cast<unsigned>(cloud.got()));
        Serial.printf("Update: %s%s%s\n", ota.stateText(), ota.error()[0] ? " - " : "", ota.error());
        break;
      case 'm':
        if (!ntfy.send("Test from the biltong box", "If you can read this, phone messages work.",
                       Ntfy::Priority::Default, "wave"))
          Serial.println("Phone: not sent - no NTFY_TOPIC in secrets.h, or the queue is full");
        break;
      case 'h':
        Serial.println("TEST: hanging the loop - the watchdog should reboot in 5 s...");
        while (true) {}   // never returns, never feeds the watchdog
      default: break;
    }
  }
}

// Log a switch change, e.g. "Door: OPEN".
void logEdge(const char* what, Edge edge, const char* activeWord, const char* inactiveWord) {
  if (edge == Edge::Activated)   Serial.printf("%s: %s\n", what, activeWord);
  if (edge == Edge::Deactivated) Serial.printf("%s: %s\n", what, inactiveWord);
}

void handleDoor() {
  // The reed is read ALL the time - before a batch, and even with the switch
  // turned off - so you can always test it. Each change is printed once.
  logEdge("Door", doorSwitch.update(),
          doorSwitchOn ? "SHUT" : "shut (ignored: door switch off)",
          doorSwitchOn ? "OPEN" : "open (ignored: door switch off)");

  // A switch that's turned off counts as shut.
  const bool open = doorSwitchOn && !doorSwitch.active();

  // Pause follows the door: opened while drying -> pause; shut -> resume.
  if (open && Batch::isDrying(batch.phase()))       batch.pause();
  else if (!open && batch.phase() == Phase::Paused) batch.resume();
}

void handleClimateSensor() {
  if (climate.update()) {
    // While drying, each reading is followed by what the brain aims for.
    const PhaseTargets* aim = control.targets();
    Serial.printf("%-6s |   Box: %5.2f C", modeName(), climate.temperatureC());
    if (aim)                                        Serial.printf(" (aim %.1f)", aim->tempC);
    else if (testRun.running() && !isnan(testRun.aimC())) Serial.printf(" (aim %.2f)", testRun.aimC());
    Serial.printf("   %5.1f %%RH", climate.humidity());
    if (aim) Serial.printf(" (%.0f-%.0f)", aim->rhLow, aim->rhHigh);
    Serial.printf("   |   Fan: %3u %%  %4u rpm   |   Heater: %3u %%   |   Door: %s",
                  fan.percent(), fan.rpm(), heater.appliedPercent(), doorText());
    if (tachDebug) Serial.printf("   (raw %5u)", fan.rawRpm());

    // Scale: grams once calibrated; otherwise say why there's no weight.
    const float g = scale.grams();
    if (!isnan(g))                                        Serial.printf("   |   Scale: %7.1f g", g);
    else if (scale.status() != Scale::Status::Ok)         Serial.print("   |   Scale: --");
    else if (!scale.calibrated())                         Serial.print("   |   Scale: not calibrated");
    if (scaleDebug && scale.averageReady())               Serial.printf("   (raw %ld)", static_cast<long>(scale.rawAverage()));

    // Progress: weight lost against the goal, or "time" when it's running on time.
    if (Batch::isDrying(batch.displayPhase()) || batch.phase() == Phase::Done) {
      const uint8_t goal = profileLoss(batch.profile());
      if (!isnan(progress.lossPct())) Serial.printf("   |   Lost %.1f %% of %u %%", progress.lossPct(), goal);
      if (!isnan(progress.integrityPts()))
        Serial.printf(" (+-%.1f pt %c)", progress.integrityPts(), progress.grade());   // how far to trust it
      if (Batch::isDrying(batch.phase()) && !progress.byWeight()) Serial.print("   |   by TIME");
      Serial.printf("   |   %.1f h", batch.batchMs() / 3600000.0f);
      if (batch.speed() != 1) Serial.printf(" (x%u)", batch.speed());
    }

    // A running test: which step, and how long is left in it.
    if (testRun.running()) {
      Serial.printf("   |   TEST %s %u/%u '%s', %u min left", testRun.programName(), testRun.stepNumber(),
                    testRun.stepCount(), testRun.stepName(), testRun.minutesLeft());
    }

    // Active warnings, by name. Bit i of the byte = warning i.
    for (uint8_t i = 0; i < WARN_COUNT; i++) {
      if (allWarnings() & (1 << i)) Serial.printf("   !%s", WARN_NAME[i]);
    }
    Serial.println();
  }

  // Over-temperature, with hysteresis: trips at 35 C, only clears below 33 C.
  // Without the gap it would flicker on/off every reading while sitting at 35.0.
  if (!climate.ok()) return;   // a missing sensor is its own fault (and blocks the heater)
  const float t = climate.temperatureC();
  if (!overTemp && t >= MAX_AIR_C) {
    overTemp = true;
    Serial.printf("OVER-TEMP: %.1f C - heater blocked\n", t);
  } else if (overTemp && t < MAX_AIR_C - MAX_AIR_HYSTERESIS_C) {
    overTemp = false;
    Serial.printf("Temperature back to %.1f C\n", t);
  }
}

// ---------- Safety interlocks ----------

// Why the heater may NOT run right now. nullptr ("no reason") = it may run.
// Every condition must be true for heat; any ONE of them failing stops it.
const char* heaterBlockReason() {
  if (!climate.ok())                                    return "sensor not OK";
  if (overTemp)                                         return "air too hot";
  if (fan.stalled() || fan.rpm() < FAN_STALL_RPM)       return "fan not proven spinning";
  if (doorSwitchOn && !doorSwitch.active())             return "door open";
  if (batch.phase() == Phase::Fault)                    return "fault active";
  if (ota.busy())                                       return "updating firmware";
  return nullptr;
}

// Apply the interlocks, and say so whenever the reason changes.
void handleHeater() {
  const char* reason = heaterBlockReason();

  static const char* lastReason = "starting";   // "static" = remembered between calls
  if (reason != lastReason) {
    if (reason) Serial.printf("Heater: BLOCKED (%s)\n", reason);
    else        Serial.println("Heater: allowed");
    lastReason = reason;
  }

  heater.update(reason == nullptr);
}

// Faults follow the health of the parts: raised while something is wrong,
// cleared by itself when it's fixed. With more than one thing that can go
// wrong, we pick ONE fault to show - the lowest number wins.
void handleFaults() {
  uint8_t wanted = 0;   // 0 = all healthy
  if (climate.status() == ClimateSensor::Status::Missing) wanted = FAULT_TEMP_SENSOR;
  else if (fan.stalled())                                 wanted = FAULT_FAN_STALL;
  else if (overTemp)                                      wanted = FAULT_OVER_TEMP;

  const bool    inFault = batch.phase() == Phase::Fault;
  const uint8_t showing = inFault ? batch.faultCode() : 0;
  if (wanted == showing) return;   // already showing the right thing

  if (inFault)     batch.clearFault();     // back to the phase it was in...
  if (wanted != 0) batch.fault(wanted);    // ...then into the new fault, if there is one
}

// ---------- Outputs ----------

// Let the brain work out its heater and fan numbers. In AUTO, pass them on to
// the outputs. In MANUAL the keys own the outputs, and the brain is told what
// they are every loop ("tracking"): otherwise its PI loop would wind up, waiting
// for heat it isn't in charge of - and 'a' would make the heater jump.
void handleControl() {
  // TEST: the test script drives the outputs (the interlocks still apply in handleHeater()).
  if (controlMode == ControlMode::Test) {
    TestInputs in;
    in.climateOk     = climate.ok();
    in.tempC         = climate.temperatureC();
    in.rh            = climate.humidity();
    in.grams         = scale.grams();
    in.heaterAllowed = heaterBlockReason() == nullptr;
    in.heaterApplied = heater.appliedPercent();
    in.fanPct        = fan.percent();
    in.fanRpm        = fan.rpm();
    testRun.update(in);

    if (testRun.running()) {
      if (heater.percent() != testRun.heaterPct()) heater.setPercent(testRun.heaterPct());
      if (fan.percent()    != testRun.fanPct())    fan.setPercent(testRun.fanPct());
      return;
    }
    // It just finished (or stopped itself): back to AUTO, below.
    controlMode = ControlMode::Auto;
    Serial.println("Mode: AUTO");
  }

  if (controlMode == ControlMode::Manual) control.takeOverFrom(heater.percent(), fan.percent());
  control.update(batch, climate, heaterBlockReason() == nullptr, heater.limitPct());
  if (controlMode != ControlMode::Auto) return;   // MANUAL: the keys own the outputs

  // Only on a change: setPercent() rewrites the PWM, and for the fan a rise
  // restarts its spin-up grace time.
  if (heater.percent() != control.heaterPct()) heater.setPercent(control.heaterPct());
  if (fan.percent()    != control.fanPct())    fan.setPercent(control.fanPct());
}

// Work out what every LED should be showing, from the batch state.
// Called every loop; that's fine because leds.set() only acts on changes.
void renderLeds() {
  // The door switch was just switched with 3 quick presses: all six LEDs say
  // which way for DOOR_FLASH_MS - solid = ON, blinking = OFF - then back to normal.
  if (doorFlashing) {
    if (millis() - doorFlashMs < DOOR_FLASH_MS) {
      constexpr Led ALL[6] = { Led::Power, Led::Phase1, Led::Phase2, Led::Phase3, Led::Done, Led::Fault };
      for (Led l : ALL) leds.set(l, doorSwitchOn ? Mode::On : Mode::Blink);
      return;
    }
    doorFlashing = false;
  }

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

// Collect everything the screen shows into one struct, and hand it over.
// Once a second, hand the dashboard's web task a fresh copy of the readings
// (it runs on the other core, so it never reads our objects directly).
void handleDashboard() {
  static uint32_t lastMs = 0;
  if (!dashboard.running() || millis() - lastMs < 1000) return;
  lastMs = millis();

  DashState s;
  s.phase       = batch.phase();
  s.dryingPhase = batch.displayPhase();
  s.profile     = batch.profile();
  s.faultCode   = batch.faultCode();
  s.batchNo     = batchLog.batchNo();
  s.batchHours  = batch.batchMs() / 3600000.0f;
  s.speed       = batch.speed();
  s.mode        = modeName();
  s.tempC       = climate.temperatureC();
  s.rh          = climate.humidity();
  if (const PhaseTargets* aim = control.targets()) {   // nullptr when not drying
    s.aimC   = aim->tempC;
    s.rhLow  = aim->rhLow;
    s.rhHigh = aim->rhHigh;
  }
  s.heaterPct      = heater.appliedPercent();
  s.heaterLimitPct = heater.limitPct();
  s.heaterBlock    = heaterBlockReason();
  s.heaterBlocked  = s.heaterBlock != nullptr && heater.percent() > 0;   // wants heat, isn't allowed
  s.fanPct         = fan.percent();
  s.fanRpm         = fan.rpm();
  s.startG         = batch.startWeightG();
  s.nowG           = scale.grams();
  s.lossPct        = progress.lossPct();
  s.integrityPts   = progress.integrityPts();
  s.grade          = progress.grade();
  s.byWeight       = progress.byWeight();
  s.door           = doorText();
  s.warnings       = allWarnings();
  s.uptimeS        = millis() / 1000;

  // The inner workings, for the Under the hood page.
  TechState t;
  t.sensor          = climate.status() == ClimateSensor::Status::Ok      ? "OK"
                    : climate.status() == ClimateSensor::Status::Missing ? "MISSING" : "STARTING";
  const PiController& pi = control.pi();
  t.avgTempC        = control.avgTempC();
  t.piError         = pi.error();
  t.piP             = pi.pTerm();
  t.piI             = pi.iTerm();
  t.piOut           = pi.output();
  t.piCeiling       = pi.outMax();
  t.piKp            = pi.kp();
  t.piTiS           = pi.tiSeconds();
  t.heaterAsked     = heater.percent();
  t.heaterEffective = heater.effectivePercent();
  t.heaterPinOn     = heater.isOn();
  t.topUsedS        = heater.topBudget().usedS();
  t.topMaxS         = heater.topBudget().maxS();
  t.topHeld         = heater.topBudget().held();
  t.highUsedS       = heater.highBudget().usedS();
  t.highMaxS        = heater.highBudget().maxS();
  t.highHeld        = heater.highBudget().held();
  t.fanRawRpm       = fan.rawRpm();
  t.fanStalled      = fan.stalled();
  t.avgRh           = control.avgRh();
  t.rhTrend         = control.rhTrend();
  t.fanUpStep       = control.fanUpStep();
  t.fanDownStep     = control.fanDownStep();
  t.dryCapOn        = control.dryCapOn();
  t.dryCapPct       = control.dryCapPct();
  t.fanDecision     = control.fanDecision();
  if (const PhaseTargets* aim = control.targets()) {
    t.fanMin = aim->fanMinPct;
    t.fanMax = aim->fanMaxPct;
  }
  t.scaleStatus     = scale.status() == Scale::Status::Ok      ? "OK"
                    : scale.status() == Scale::Status::Missing ? "MISSING" : "STARTING";
  t.scaleCalibrated = scale.calibrated();
  t.scaleRaw        = scale.averageReady() ? scale.rawAverage() : 0;
  t.scaleZero       = scale.zero();
  t.gramsPerCount   = scale.gramsPerCount();
  t.startTempC      = batch.startTempC();
  t.phaseHours      = batch.phaseMs() / 3600000.0f;
  t.startStep       = startStepName();
  t.startPrompt     = startStepPrompt();
  t.stillBlocks     = still.blocks();
  t.stillSpread     = still.spread();
  t.stillWaitS      = (zeroing() || weighing()) ? (millis() - stillWaitStartMs) / 1000 : 0;
  t.doorSwitchOn    = doorSwitchOn;
  t.doorShut        = doorSwitch.active();
  t.phoneOn         = ntfy.enabled();
  t.phoneSent       = ntfy.sent();
  t.phoneFailed     = ntfy.failed();
  t.phoneDropped    = ntfy.dropped();
  t.phoneWaiting    = ntfy.waiting();
  t.phoneLast       = ntfy.lastCode();
  t.cloud           = cloud.stateText();
  t.cloudError      = cloud.errorText();
  t.cloudSent       = cloud.sent();
  t.cloudGot        = cloud.got();
  t.cloudWatched    = cloud.watched();
  t.pinSet          = Secrets::hoodPin()[0] != '\0';
  t.update          = ota.stateText();
  t.updateError     = ota.error();
  t.updatePct       = ota.percent();
  t.updateCode      = ota.httpCode();
  t.updateTrial     = ota.onTrial();
  strncpy(t.updateTag, ota.tag(), sizeof(t.updateTag) - 1);
  dashboard.publish(s, t);
}

// Changes asked for on the Under the hood page. The web task only queues
// them (web_dashboard.h); they're carried out here, in loop(), with the same
// functions the keys and the button use - so every rule still applies.
void applySettings() {
  heater.setLimits(live.heaterTopMin * 60.0f, live.heaterHighMin * 60.0f);
}

void handleWebCommands() {
  WebCmd c;
  while (dashboard.takeCommand(c)) {
    using T = WebCmd::Type;
    const bool drivesOutputs = c.type == T::Auto || c.type == T::Manual || c.type == T::Heater || c.type == T::Fan;
    if (drivesOutputs && controlMode == ControlMode::Test) {
      Serial.println("Dashboard: refused - a test is running (it drives the heater and fan)");
      continue;
    }
    const uint8_t pct = static_cast<uint8_t>(constrain(lroundf(c.value), 0L, 100L));
    switch (c.type) {
      case T::Auto:   enterAuto("Under the hood page"); break;
      case T::Manual: enterManual(); break;
      case T::Heater:
        enterManual();
        heater.setPercent(pct);
        Serial.printf("Dashboard: heater set to %u %%\n", pct);
        break;
      case T::Fan:
        enterManual();
        fan.setPercent(pct);
        Serial.printf("Dashboard: fan set to %u %%\n", pct);
        break;
      case T::Door:
        if ((c.value > 0.5f) != doorSwitchOn) setDoorSwitch(c.value > 0.5f);
        break;
      case T::Set:
        if (const char* why = Settings::set(c.index, c.value)) Serial.printf("Dashboard: setting refused - %s\n", why);
        applySettings();
        break;
      case T::ResetSettings:
        Settings::resetAll();
        applySettings();
        break;
    }
  }
}

// ---------- Remote: updates and the cloud (v1.2.0) ----------

// A new firmware is downloaded and checked: restart into it. The heater off
// first and the batch saved, so it carries on exactly where it was.
void restartForUpdate() {
  heater.setPercent(0);
  heater.update(false);     // off now, not at the end of its 2 s window
  store.saveNow(batch);
  Serial.println("Update: restarting into the new firmware");
  Serial.flush();           // wait until the line is out
  ESP.restart();
}

void handleRemote() {
  // The update trial: keep the new firmware, or go back to the old one.
  ota.update(cloud.enabled(), cloud.reachedOnce());
  if (const char* news = ota.takeNews())   ntfy.send("Droog firmware", news, Ntfy::Priority::High, "arrows_counterclockwise");
  if (ota.restartDue()) restartForUpdate();
}

void handleDisplay() {
  DisplayData d;
  d.phase         = batch.phase();
  d.dryingPhase   = batch.displayPhase();
  d.profile       = batch.profile();
  d.faultCode     = batch.faultCode();
  d.climateOk     = climate.ok();
  d.tempC         = climate.temperatureC();
  d.rh            = climate.humidity();
  d.targets       = control.targets();
  d.lossPct       = progress.lossPct();
  d.integrityPts  = progress.integrityPts();
  d.endZeroG      = progress.endZeroG();
  d.realLossPct   = progress.realLossPct();
  d.grade         = progress.grade();
  d.byWeight      = progress.byWeight();
  d.startG        = batch.startWeightG();
  d.nowG          = scale.grams();
  d.batchHours    = batch.batchMs() / 3600000.0f;
  d.speed         = batch.speed();
  d.heaterPct     = heater.appliedPercent();
  d.heaterBlocked = heaterBlockReason() != nullptr && heater.percent() > 0;   // wants heat, isn't allowed
  d.heaterLimitPct = heater.limitPct();
  d.fanPct        = fan.percent();
  d.fanRpm        = fan.rpm();
  d.mode          = modeName();
  d.warnings      = allWarnings();
  d.menuActive    = testMenu;
  d.menuChoice    = menuChoice;
  d.testState     = testRun.state();
  d.testProgram   = testRun.programName();
  d.testStep      = testRun.stepNumber();
  d.testSteps     = testRun.stepCount();
  d.testStepName  = testRun.stepName();
  d.testMinLeft   = testRun.minutesLeft();
  d.testAimC      = testRun.aimC();
  d.startFlow     = static_cast<uint8_t>(startFlow);
  d.stillSpread   = still.spread();
  display.update(d);
}

// ---------- Main ----------

void setup() {
  // Outputs to a safe state FIRST. The heater before anything else: OFF.
  heater.begin();
  leds.begin();

  // Take the fan back straight away. While the pin isn't driven (power-up,
  // uploading, a crash) the fan's own pull-up makes it run flat out - on purpose:
  // full cooling is the safe failure. Doing this first keeps that roar to a blip.
  // begin() leaves it at 0 %; the brain (AUTO) decides from the first loop().
  fan.begin();

  Serial.begin(115200);
  delay(1500);
  Serial.printf("\n=== Droog v%s ===\n", FW_VERSION);

  // The tunable numbers (Under the hood page), saved in flash. Before anything
  // reads them: the heater's time limits, the recipe, the PI gains.
  Settings::begin();
  applySettings();
  // The Wi-Fi login, phone topic, cloud login and PIN: from secrets.h (a USB
  // build) into flash, then back out (secret_store.h). Before Wi-Fi starts.
  Secrets::begin();
  // Was this firmware just installed over the internet? Then it's on trial (ota.h).
  ota.begin();
  Serial.printf("Last restart: %s\n", Watchdog::lastResetReason());
  Serial.println("Mode: AUTO. Any fan/heater key = MANUAL, a = back to AUTO, p = control debug, s = bench speed-up");
  Serial.println("Keys: +/- = heater, x = heater off, 0-9/f = fan, t = tach debug, l/d = logs, h = watchdog test");
  Serial.printf("Heater: up to %u %%, but above %u %% for %u min at most and above %u %% for %u min at most"
                " (allowed right now: up to %u %%)\n",
                HEATER_MAX_PCT, HEATER_HIGH_PCT, static_cast<unsigned>(lroundf(live.heaterTopMin)),
                HEATER_SUSTAINED_PCT, static_cast<unsigned>(lroundf(live.heaterHighMin)), heater.limitPct());
  Serial.println("Scale keys: z = zero (EMPTY rack), c = calibrate (known mass on), w = raw view");
  Serial.println("Tests: u = heat step-up, q = quick, i = tune, v = check, g = send the last test log (or 5 quick presses in READY)");
  Serial.println("Reset: R twice = forget the saved batch and test, back to READY");
  Serial.println("Wi-Fi: n = status, m = test message to your phone");

  // I2C bus at 100 kHz (standard speed: reliable over the ~40 cm sensor lead).
  Wire.begin(PIN_I2C_SDA, PIN_I2C_SCL, 100000);
  sht41.begin(Wire);
  display.begin(Wire);   // the OLED shares the bus (address 0x3C)

  scale.begin();
  if (scale.calibrated()) Serial.println("Scale: zero and calibration loaded from flash");
  else                    Serial.println("Scale: NOT calibrated yet - empty rack 'z', then known mass 'c'");

  // Door switch: in use unless 3 quick presses turned it off (saved in flash).
  // getBool's second value is the default, for the very first boot.
  doorPrefs.begin("biltongset", /*readOnly=*/false);
  doorSwitchOn = doorPrefs.getBool("doorOn", DOOR_SWITCH_FITTED);
  doorSwitch.begin();
  Serial.printf("Door switch: %s - door %s (3 quick presses = switch on/off)\n",
                doorSwitchOn ? "ON" : "OFF (ignored)", doorSwitch.active() ? "SHUT" : "OPEN");

  button.begin();
  batch.begin();

  // Power-cut resume: load the last saved batch, if there is one.
  store.begin();
  Batch::Snapshot saved;
  if (store.load(saved)) batch.restore(saved);

  batchLog.begin();   // first ever boot formats the flash area: a few seconds, once

  // A tuning test cut off by a power cut (or a USB <-> buck swap) carries on.
  testRun.begin();
  if (testRun.running()) controlMode = ControlMode::Test;

  // Wi-Fi: starts the first try and returns straight away (no waiting here).
  wifi.begin();

  // Phone messages: the sending task starts now, and sends once Wi-Fi is up.
  // A batch that was running before this restart gets a "restarted" message.
  ntfy.begin();
  alerts.begin(alertInputs(), Watchdog::lastResetReason(), ntfy);

  // The dashboard needs Wi-Fi's network stack, which wifi.begin() has started -
  // unless there's no secrets.h, in which case there's no network to serve on.
  if (wifi.state() != WifiLink::State::Off) dashboard.begin(ota);

  // The cloud link uses the dashboard's readings and checks, so it starts
  // after it - and only with a cloud login in flash.
  if (dashboard.running()) cloud.begin(dashboard);
  else                     Serial.println("Cloud: OFF - no Wi-Fi");

  // Start the watchdog LAST, so the slow start-up above can't trip it.
  Watchdog::begin(WATCHDOG_TIMEOUT_S);
}

void loop() {
  Watchdog::feed();   // "still alive" - must happen at least every 5 s

  // 1. Inputs
  handleWebCommands();   // changes asked for on the Under the hood page
  handleButton();
  handleSerialKeys();
  handleDoor();
  handleClimateSensor();
  fan.update();          // works out the RPM and the stall check, once a second
  scale.update();        // takes a reading whenever the amplifier has one (10 a second)

  // 2. Logic
  handleFaults();
  batch.update();
  handleStartFlow();               // the two-press start: zero, then the start weight
  progress.update(batch, scale, climate.temperatureC());   // may move the batch on to the next phase
  handleModeTimeout();   // MANUAL -> AUTO if forgotten during a batch

  // 3. Outputs
  handleControl();       // the brain's heater and fan numbers (used in AUTO)
  handleHeater();        // interlocks first, then the 2-second ON/OFF window
  renderLeds();
  leds.update();
  handleDisplay();       // redraws the OLED once a second
  store.update(batch);   // saves to flash only when something changed

  // 4. Records
  LogValues values;
  values.tempC = climate.temperatureC();   // NAN if the sensor is missing -> empty cell
  values.rh    = climate.humidity();
  values.fanPct    = fan.percent();
  values.heaterPct = heater.appliedPercent();
  values.weightG   = scale.grams();          // NAN (empty cell) until calibrated
  values.lossPct   = progress.lossPct();
  values.integrityPts = progress.integrityPts();
  values.warnings  = allWarnings();          // names go in the note column
  values.event     = progress.takeLogNote();  // the zero check's result, once
  batchLog.update(batch, values);

  // 5. Connections: last, and never in charge of anything above.
  wifi.update();         // joins, re-joins after a drop-out, starts biltong.local and the clock
  alerts.update(alertInputs(), ntfy);   // queues a phone message when something changes
  handleDashboard();                    // once a second: fresh readings for the web page
  handleRemote();                       // the update trial; restarts into a new firmware
}
