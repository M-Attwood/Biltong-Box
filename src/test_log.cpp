// test_log.cpp - see test_log.h for the file format.

#include "test_log.h"
#include <LittleFS.h>
#include "config.h"
#include "watchdog.h"

namespace {
constexpr const char* COLUMNS = "t_s,step,heater_cmd,heater_pct,fan_pct,rpm,temp_c,rh_pct,weight_g,aim_c,note\n";

// Add ",value" to the line, or just "," (an empty cell) if there's no value.
int addValue(char* line, size_t cap, int n, float v, uint8_t decimals) {
  if (isnan(v)) return n + snprintf(line + n, cap - n, ",");
  return n + snprintf(line + n, cap - n, ",%.*f", decimals, v);
}
}  // namespace

void TestLog::begin() {
  // batchLog.begin() mounted the file system already; if it's mounted,
  // begin() just says so and returns true.
  if (!LittleFS.begin(/*formatOnFail=*/false)) {
    Serial.println("Test log: file system not available - tests can't be logged");
    return;
  }
  ready_ = true;
  prefs_.begin("biltongtest", /*readOnly=*/false);
  testNo_ = prefs_.getUShort("testNo", 0);
}

void TestLog::path(char* out, size_t cap, uint16_t n) const {
  snprintf(out, cap, "/test_%04u.csv", n);
}

bool TestLog::open(const char* settingsLine) {
  if (!ready_) return false;
  testNo_++;
  prefs_.putUShort("testNo", testNo_);
  prune();

  char p[24];
  path(p, sizeof(p), testNo_);
  File f = LittleFS.open(p, FILE_WRITE);
  if (!f) {
    Serial.printf("Test log: can't create %s\n", p);
    return false;
  }
  f.print(settingsLine);
  f.print("\n");
  f.print(COLUMNS);
  f.close();
  Serial.printf("Test log: %s\n", p);
  return true;
}

void TestLog::write(const TestRow& r) {
  char line[160];
  int n = snprintf(line, sizeof(line), "%lu,%u,%u,%u,%u,%u",
                   static_cast<unsigned long>(r.tS), r.step, r.heaterCmd, r.heaterPct, r.fanPct, r.rpm);
  n = addValue(line, sizeof(line), n, r.tempC, 2);   // 2 decimals: the SHT41 resolves 0.01 C
  n = addValue(line, sizeof(line), n, r.rh,    1);
  n = addValue(line, sizeof(line), n, r.grams, 1);
  n = addValue(line, sizeof(line), n, r.aimC,  2);
  snprintf(line + n, sizeof(line) - n, ",%s\n", r.note);
  append(line);
}

void TestLog::writeNote(uint32_t tS, const char* note) {
  char line[96];
  snprintf(line, sizeof(line), "%lu,,,,,,,,,,%s\n", static_cast<unsigned long>(tS), note);
  append(line);
}

void TestLog::append(const char* line) {
  if (!ready_ || testNo_ == 0) return;
  char p[24];
  path(p, sizeof(p), testNo_);
  File f = LittleFS.open(p, FILE_APPEND);
  if (!f) return;   // a missed row is not worth stopping the test for
  f.print(line);
  f.close();        // closed every row: a power cut loses at most one
}

// Keep only the newest TEST_LOG_KEEP files: delete the ones whose number is too old.
void TestLog::prune() {
  if (testNo_ <= TEST_LOG_KEEP) return;
  for (uint16_t n = 1; n <= testNo_ - TEST_LOG_KEEP; n++) {
    char p[24];
    path(p, sizeof(p), n);
    if (LittleFS.exists(p)) {
      LittleFS.remove(p);
      Serial.printf("Test log: deleted old %s\n", p);
    }
  }
}

void TestLog::dumpLatest() {
  if (!ready_ || testNo_ == 0) { Serial.println("Test log: no test file yet"); return; }
  char p[24];
  path(p, sizeof(p), testNo_);
  File f = LittleFS.open(p, FILE_READ);
  if (!f) { Serial.printf("Test log: %s not found\n", p); return; }

  // These start/end markers are what the PC fetch script looks for.
  Serial.printf("--- %s ---\n", p);
  while (f.available()) {
    Serial.println(f.readStringUntil('\n'));
    Watchdog::feed();   // ~30 s for a long test at 115200 baud
  }
  Serial.println("--- end ---");
}
