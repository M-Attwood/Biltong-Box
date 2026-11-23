// test_run.h - scripted test programs that collect data for tuning the
// controller from your real box (run them in step 11: empty tub, door shut).
//
//   HEAT test (about 12 min at the 60 % cap: does the heater work at every level?)
//     base 2 min -> 20 %, 30 %, 40 % ... up to the cap, 1 min each -> cool 5 min
//     The PC script shows how fast the box warms at each step.
//
//   TUNE test (3 h, open loop: fixed heater and fan steps)
//     base 15 min -> heat 60 min -> fan 50 % 30 min -> half heat (fan 20 %) 30 min -> cool 45 min
//     The PC script fits a heat model to it and picks new PI gains.
//
//   CHECK test (about 2.75 h, closed loop: the real PI with config.h's gains)
//     base 15 min -> aim base + 60 % of reach 60 min -> same aim, fan 45 % 45 min
//     -> aim base + 30 % of reach 45 min. The PC script measures overshoot and settling.
//
//   QUICK test (30 min: base 5, heat 10, PI holding base + half the reach 10, cool 5)
//     Proves the whole chain (menu, log, fetch, analysis) works. Too short to tune from.
//
// Starting one, with no laptop needed:
//   5 quick presses in READY -> TESTS menu on the OLED (main.cpp).
//   With the laptop: 'u' = heat, 'i' = tune, 'v' = check, 'q' = quick.
//
// Power cuts: the test saves its place to flash every minute and at each step,
// and carries on after a reboot (e.g. swapping USB for the buck converter).
// Faults don't stop it: the interlocks block the heat and the log shows what
// the heater REALLY did, which is what the model fit uses.
//
// "Base" = the box temperature with the heater off (the room, plus a little
// from the electronics): the average of the base step's last 10 min.
// "Reach" = how far the heater can lift the box: BOX_LIFT_AT_100PCT_C x HEATER_SUSTAINED_PCT.
// Heater levels are fractions of HEATER_SUSTAINED_PCT - the most heat with no time
// limit - so the heater's time limits never cut a test step short. (The heat
// test's exact %s go up to 100 %, but its 1-minute steps stay inside the limits.)

#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "averager.h"
#include "pi_controller.h"
#include "test_log.h"
#include "config.h"

// What the test needs from the rest of the box, filled in by main.cpp each loop.
struct TestInputs {
  bool     climateOk;
  float    tempC;
  float    rh;
  float    grams;          // NAN = no weight
  bool     heaterAllowed;  // the interlocks would let the heater run
  uint8_t  heaterApplied;  // what the heater is really doing
  uint8_t  fanPct;
  uint16_t fanRpm;
};

struct TestStep;   // "there is a struct called TestStep" - its insides are in test_run.cpp

class TestRun {
public:
  enum class Program : uint8_t { Tune, Check, Quick, Heat };
  enum class State   : uint8_t { Idle, Running, Finished };   // Finished = done, not yet acknowledged

  void begin();                         // after batchLog.begin(). Resumes a test cut off by a reboot
  bool start(Program p);
  void stop(const char* why);           // abandon it (keys, button)
  void acknowledge();                   // "seen it": Finished -> Idle (a button press)
  void forget();                        // the 'R R' reset: stop it if running, wipe its saved place
  void update(const TestInputs& in);    // call every loop
  void dumpLatestLog() { log_.dumpLatest(); }

  State       state() const      { return state_; }
  bool        running() const    { return state_ == State::Running; }
  uint8_t     heaterPct() const  { return heaterPct_; }   // the outputs it wants
  uint8_t     fanPct() const     { return fanPct_; }
  const char* programName() const;
  uint8_t     stepNumber() const { return step_ + 1; }    // 1-based, for people
  uint8_t     stepCount() const  { return count_; }
  const char* stepName() const;
  uint16_t    minutesLeft() const;                         // in the current step
  float       aimC() const       { return aimC_; }         // NAN in open-loop steps

private:
  void choose(Program p);               // point steps_ / count_ at the script
  void enterStep(uint8_t i);
  void finish();
  void save();                          // its place, to flash (power-cut resume)
  uint32_t secondsIn() const { return (millis() - startMs_) / 1000; }

  State           state_   = State::Idle;
  Program         program_ = Program::Heat;
  const TestStep* steps_   = nullptr;   // the chosen script
  uint8_t         count_   = 0;
  uint8_t         step_    = 0;
  uint32_t        startMs_ = 0;         // when the test "started" (shifted on a resume)
  uint32_t        stepStartMs_  = 0;
  uint32_t        lastSampleMs_ = 0;
  uint32_t        lastSaveMs_   = 0;
  uint8_t         samples_ = 0;         // samples since the last row
  const char*     note_    = "";        // goes in the next row

  Averager tempAvg_, rhAvg_, gramsAvg_;  // 10 s averages for each row
  Averager baseAvg_;                     // the base step's last 10 min
  float    baseC_ = NAN;
  float    aimC_  = NAN;

  uint8_t heaterPct_ = 0;
  uint8_t fanPct_    = 0;

  // Closed-loop steps use the SAME PI as a real batch, with config.h's gains:
  // that's exactly what the check test is checking.
  // Topped at HEATER_SUSTAINED_PCT, so a test never runs into the time limits.
  PiController pi_{ HEATER_KP, HEATER_TI_S, 0.0f, static_cast<float>(HEATER_SUSTAINED_PCT) };

  TestLog     log_;
  Preferences prefs_;
};
