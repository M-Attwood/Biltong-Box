// web_dashboard.h - the dashboard at http://biltong.local (step 15) and its
// "Under the hood" page (v1.1.0).
//
// A small web server, run as its own FreeRTOS task on core 0 (like the phone
// messages), so a browser downloading a big log file can never hold up loop().
//
//   GET  /                     the dashboard (web_page.h)
//   GET  /hood                 Under the hood: controls, every detail, settings (web_hood.h)
//   GET  /droog.css            the look both pages share (web_css.h)
//   GET  /api/now              live readings as JSON
//   GET  /api/tech             every technical detail as JSON
//   GET  /api/settings         the editable settings, with their ranges
//   GET  /api/files            the CSV log files, as JSON
//   GET  /log?file=NAME        one CSV log (add &download=1 to save it)
//   POST /api/control          cmd = auto | manual | heater | fan | door, value
//   POST /api/set              key, value: change one setting
//   POST /api/settings/reset   every setting back to its default
//
// Two tasks, one set of readings: loop() owns the batch, sensors and outputs,
// and the web task must never touch them while loop() is half-way through
// changing them. So:
//   - READING: once a second loop() copies what the pages need into a DashState
//     and a TechState ("publish"); the web task copies them back out to answer.
//     A MUTEX ("mutual exclusion") guards the copy, so neither side ever sees a
//     half-written one.
//   - CHANGING: the web task never changes anything itself. It drops a WebCmd
//     into a QUEUE, and loop() carries it out (handleWebCommands in main.cpp) -
//     the same mailbox idea as the phone messages, the other way round.
//
// No PIN, by choice: anyone on the home Wi-Fi can use the controls. The safety
// layers (35 C ceiling, interlocks, heater time limits, watchdog) can't be
// switched off from here.

#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include "batch.h"
#include "profile.h"

// Everything /api/now reports. Only numbers, flags and pointers to fixed
// texts (string literals live for ever), so copying it is safe.
struct DashState {
  Batch::Phase phase       = Batch::Phase::Ready;   // PAUSED / FAULT included
  Batch::Phase dryingPhase = Batch::Phase::Ready;   // underneath a PAUSED / FAULT
  Profile      profile     = Profile::Medium;
  uint8_t      faultCode   = 0;
  uint16_t     batchNo     = 0;                     // its log file: batch_0003.csv
  float        batchHours  = 0.0f;
  uint16_t     speed       = 1;                     // bench speed-up
  const char*  mode        = "AUTO";

  float tempC = NAN, rh = NAN;                      // NAN = no reading
  float aimC  = NAN, rhLow = NAN, rhHigh = NAN;     // NAN = not drying (aimC: no heat either)
  float aimShiftC = 0;                              // v1.2.0: the warm (+) / cool (-) shift in aimC

  uint8_t     heaterPct      = 0;                   // what it's really doing
  bool        heaterBlocked  = false;               // wants heat, an interlock says no
  const char* heaterBlock    = nullptr;             // why (nullptr = not blocked)
  uint8_t     fanPct         = 0;
  uint16_t    fanRpm         = 0;

  float startG = NAN, nowG = NAN, lossPct = NAN, integrityPts = NAN;
  float plateauPct = NAN, plateauTauH = NAN, etaTargetH = NAN;   // v1.2.0: the drying-curve forecast
  char  grade    = '-';
  bool  byWeight = false;

  const char* door     = "no switch";
  uint16_t    warnings = 0;                         // WARN_ bit flags
  uint32_t    uptimeS  = 0;
};

// Everything /api/tech reports on top of DashState: the box's inner workings.
struct TechState {
  // Climate and the heater's PI loop
  const char* sensor     = "STARTING";
  float avgTempC = NAN, piError = NAN, piP = NAN, piI = NAN, piOut = NAN, piCeiling = NAN, piKp = NAN, piTiS = NAN;
  // Heater
  uint8_t heaterAsked = 0;
  bool    heaterPinOn = false;
  float   heaterAvg = NAN;                          // the PI's 2-min average (what the fan sees)
  bool    flatOut = false, spare = false;          // flat out below the aim / room to spare at it
  float   baseAimC = NAN;                          // the recipe's aim, before the shift
  // Fan and its humidity controller
  uint16_t    fanRawRpm = 0;
  bool        fanStalled = false;
  float       avgRh = NAN, rhTrend = NAN;
  uint8_t     fanUpStep = 0, fanDownStep = 0, dryCapPct = 100, heatCapPct = 100, fanMin = 0, fanMax = 100;
  bool        dryCapOn = false, heatCapOn = false;
  float       waterGm3 = NAN;                      // water in the box air, g per m3
  const char* fanDecision = "";
  // Scale and weighing
  const char* scaleStatus = "STARTING";
  bool    scaleCalibrated = false;
  int32_t scaleRaw = 0, scaleZero = 0;
  float   gramsPerCount = 0, startTempC = NAN;
  float   lossPerDay = NAN;                        // v1.2.0: points lost in the last 24 h
  bool    goalHigh = false;
  // Batch and the two-press start
  float       phaseHours = 0;
  const char* startStep   = "-";
  const char* startPrompt = "";
  uint8_t     stillBlocks = 0;                      // of 3 needed
  float       stillSpread = NAN;                    // g between the 20 s blocks
  uint16_t    stillWaitS  = 0;
  bool        doorSwitchOn = true, doorShut = true;
  // Phone messages
  bool     phoneOn = false;
  uint32_t phoneSent = 0, phoneFailed = 0, phoneDropped = 0, phoneWaiting = 0;
  int32_t  phoneLast = 0;
};

// A change asked for on the web page, carried out by loop().
struct WebCmd {
  enum class Type : uint8_t { Auto, Manual, Heater, Fan, Door, Set, ResetSettings };
  Type    type;
  uint8_t index;    // Set: which setting (settings.h)
  float   value;
};

class WebDashboard {
public:
  void begin();                                              // setup(), after wifi.begin()
  void publish(const DashState& s, const TechState& t);      // loop(), once a second
  bool takeCommand(WebCmd& c);                               // loop(): the next change asked for, if any
  bool running() const { return lock_ != nullptr; }

private:
  static void taskEntry(void* self);
  void run();                          // the task: answers requests, for ever

  void handlePage();
  void handleHood();
  void handleCss();
  void handleNow();
  void handleTech();
  void handleSettings();
  void handleFiles();
  void handleLog();
  void handleControl();
  void handleSet();
  void handleReset();
  bool queueCommand(const WebCmd& c);
  void replyJson(int code, const char* json);
  void replyError(int code, const char* why);
  bool snapshot(DashState& s, TechState* t = nullptr);   // copy out under the mutex

  WebServer         server_{80};       // port 80: the normal one for http://
  SemaphoreHandle_t lock_ = nullptr;   // the mutex that guards state_ and tech_
  QueueHandle_t     cmds_ = nullptr;   // web task -> loop()
  DashState         state_;
  TechState         tech_;
  char              json_[6144];       // the JSON answers are built here (kept off the task's stack)
};
