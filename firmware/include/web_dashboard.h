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
//   POST /api/ota              tag: install that GitHub release (ota.h, v1.2.0)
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
// No PIN at home, by choice: anyone on the home Wi-Fi can use the controls.
// Over the internet (cloud_link.h) the Under the hood requests need the PIN.
// The safety layers (35 C ceiling, interlocks, heater time limits, watchdog)
// can't be switched off from either.
//
// v1.2.0: the JSON answers (WebJson::) and the checked changes (control, set,
// resetSettings) are public, so the cloud link sends and does exactly what
// this web server does.

#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <freertos/queue.h>
#include "batch.h"
#include "profile.h"

class Ota;   // ota.h: "there is a class called Ota" is all this file needs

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
  float aimC  = NAN, rhLow = NAN, rhHigh = NAN;     // NAN = not drying

  uint8_t     heaterPct      = 0;                   // what it's really doing
  uint8_t     heaterLimitPct = 100;                 // its time limits right now
  bool        heaterBlocked  = false;               // wants heat, an interlock says no
  const char* heaterBlock    = nullptr;             // why (nullptr = not blocked)
  uint8_t     fanPct         = 0;
  uint16_t    fanRpm         = 0;

  float startG = NAN, nowG = NAN, lossPct = NAN, integrityPts = NAN;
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
  uint8_t heaterAsked = 0, heaterEffective = 0;
  bool    heaterPinOn = false;
  float   topUsedS = 0, topMaxS = 0, highUsedS = 0, highMaxS = 0;
  bool    topHeld = false, highHeld = false;
  // Fan and its humidity controller
  uint16_t    fanRawRpm = 0;
  bool        fanStalled = false;
  float       avgRh = NAN, rhTrend = NAN;
  uint8_t     fanUpStep = 0, fanDownStep = 0, dryCapPct = 100, fanMin = 0, fanMax = 100;
  bool        dryCapOn = false;
  const char* fanDecision = "";
  // Scale and weighing
  const char* scaleStatus = "STARTING";
  bool    scaleCalibrated = false;
  int32_t scaleRaw = 0, scaleZero = 0;
  float   gramsPerCount = 0, startTempC = NAN;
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
  // Remote: the cloud link and firmware updates (v1.2.0)
  const char* cloud       = "off";      // off | waiting for Wi-Fi | connecting | connected | ...
  const char* cloudError  = "";
  uint32_t    cloudSent = 0, cloudGot = 0;
  bool        cloudWatched = false;     // a remote page is open
  bool        pinSet = false;           // a hood PIN exists (no PIN = no remote hood)
  const char* update      = "idle";     // idle | downloading | installed | failed
  const char* updateError = "";
  uint8_t     updatePct   = 0;
  int16_t     updateCode  = 0;          // GitHub's HTTP answer, when it said no
  bool        updateTrial = false;      // this firmware is on trial (just updated)
  char        updateTag[16] = "";       // the release being installed
};

// The JSON answers, built into any buffer. The web pages and the cloud link
// both use them, so they always send exactly the same thing. Each returns
// how long the text is.
namespace WebJson {
size_t now(char* buf, size_t cap, const DashState& s);
size_t tech(char* buf, size_t cap, const DashState& s, const TechState& t);
size_t settings(char* buf, size_t cap);
size_t files(char* buf, size_t cap);
size_t error(char* buf, size_t cap, const char* why);   // {"ok":false,"error":"..."}
}  // namespace WebJson

// A log file name that's safe to open: letters, digits, _ - . and ending in
// .csv - never a "/" or "..". Used by the web server and the cloud link.
bool safeLogName(const char* name);

// A change asked for on the web page, carried out by loop().
struct WebCmd {
  enum class Type : uint8_t { Auto, Manual, Heater, Fan, Door, Set, ResetSettings };
  Type    type;
  uint8_t index;    // Set: which setting (settings.h)
  float   value;
};

class WebDashboard {
public:
  void begin(Ota& ota);                                      // setup(), after wifi.begin()
  void publish(const DashState& s, const TechState& t);      // loop(), once a second
  bool takeCommand(WebCmd& c);                               // loop(): the next change asked for, if any
  bool running() const { return lock_ != nullptr; }
  bool snapshot(DashState& s, TechState* t = nullptr);       // any task: a copy of the latest readings

  // A change asked for - from the web page, or from the cloud link. Checked
  // here, then queued for loop(). The answer is an HTTP-style code: 200 =
  // queued; 400 = bad request, 409 = not now, 503 = busy, each with *why.
  // value is text, straight from the request (e.g. "40").
  int control(const char* cmd, const char* value, const char*& why);   // auto | manual | heater | fan | door
  int set(const char* key, const char* value, const char*& why);
  int resetSettings(const char*& why);
  int update(const char* tag, const char*& why);                       // install a GitHub release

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
  void handleOta();
  void reply(int code, const char* why);   // {"ok":true}, or the error
  bool queueCommand(const WebCmd& c);
  void replyJson(int code, const char* json);
  void replyError(int code, const char* why);

  WebServer         server_{80};       // port 80: the normal one for http://
  SemaphoreHandle_t lock_ = nullptr;   // the mutex that guards state_ and tech_
  QueueHandle_t     cmds_ = nullptr;   // web task -> loop()
  Ota*              ota_  = nullptr;   // firmware updates (ota.h)
  DashState         state_;
  TechState         tech_;
  char              json_[6144];       // the JSON answers are built here (kept off the task's stack)
};
