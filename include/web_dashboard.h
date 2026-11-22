// web_dashboard.h - the dashboard at http://biltong.local (step 15).
//
// A small web server, run as its own FreeRTOS task on core 0 (like the phone
// messages), so a browser downloading a big log file can never hold up loop().
//
//   GET /                  the page (web_page.h)
//   GET /api/now           live readings as JSON
//   GET /api/files         the CSV log files, as JSON
//   GET /log?file=NAME     one CSV log (add &download=1 to save it)
//
// Two tasks, one set of readings: loop() owns the batch, sensors and outputs,
// and the web task must never read them while loop() is half-way through
// changing them. So once a second loop() copies what the page needs into a
// DashState ("publish"), and the web task copies it back out to answer. A
// MUTEX ("mutual exclusion") guards the copy: whoever holds it goes first,
// the other waits a few microseconds. Neither ever sees a half-written copy.
//
// Read-only on purpose: the page can look, but it can't start, stop or heat
// anything. Controls need more thought (who on the network may use them).

#pragma once
#include <Arduino.h>
#include <WebServer.h>
#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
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

class WebDashboard {
public:
  void begin();                        // setup(), after wifi.begin(): starts the server task
  void publish(const DashState& s);    // loop(), once a second: the latest readings
  bool running() const { return lock_ != nullptr; }

private:
  static void taskEntry(void* self);
  void run();                          // the task: answers requests, for ever

  void handlePage();
  void handleNow();
  void handleFiles();
  void handleLog();

  WebServer         server_{80};       // port 80: the normal one for http://
  SemaphoreHandle_t lock_ = nullptr;   // the mutex that guards state_
  DashState         state_;
  char              json_[4096];       // /api/now is built here (kept off the task's stack)
};
