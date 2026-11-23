// test_log.h - the fast log for the tuning tests: a CSV row every 10 s.
//
// One file per test: /test_0001.csv, /test_0002.csv, ... (the newest
// TEST_LOG_KEEP are kept). A 12.5 h heat test is about 4,500 rows / 300 KB.
//
// The file starts with a comment line holding the settings the test ran
// with, so the PC script knows them:
//   # biltong test,program=heat,heater_cap=30,kp=20.0,ti_s=900,lift_at_100=4.5
//   t_s,step,heater_cmd,heater_pct,fan_pct,rpm,temp_c,rh_pct,weight_g,aim_c,note
//
// heater_cmd = what the test asked for; heater_pct = what really happened
// (0 if an interlock blocked it). Empty cell = not measured.

#pragma once
#include <Arduino.h>
#include <Preferences.h>

struct TestRow {
  uint32_t    tS;          // seconds since the test started
  uint8_t     step;        // 1, 2, 3 ...
  uint8_t     heaterCmd;
  uint8_t     heaterPct;
  uint8_t     fanPct;
  uint16_t    rpm;
  float       tempC;       // the 10 s averages (NAN = no reading)
  float       rh;
  float       grams;
  float       aimC;        // NAN in open-loop steps
  const char* note;        // "" for none
};

class TestLog {
public:
  void begin();                                // after batchLog.begin() has mounted the file system
  bool open(const char* settingsLine);         // start a new file
  void write(const TestRow& r);
  void writeNote(uint32_t tS, const char* note);   // a row with only a time and a note
  void dumpLatest();                           // print the newest test file (for the PC fetch script)

private:
  void path(char* out, size_t cap, uint16_t n) const;
  void append(const char* line);
  void prune();

  bool        ready_  = false;
  uint16_t    testNo_ = 0;
  Preferences prefs_;
};
