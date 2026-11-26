// batch_log.cpp - see batch_log.h for the behaviour.

#include "batch_log.h"
#include <LittleFS.h>
#include "config.h"
#include "watchdog.h"
#include "warnings.h"
#include "profile.h"
#include "settings.h"
#include <time.h>

namespace {
constexpr const char* CSV_HEADER =
    "batch_s,clock,phase,temp_c,aim_c,rh_pct,weight_g,fan_pct,fan_rpm,heater_pct,loss_pct,integrity_pt,plateau_pct,note\n";
constexpr time_t CLOCK_SET_AFTER = 1700000000;   // before Nov 2023 = the internet time hasn't arrived
}  // namespace

void BatchLog::begin() {
  // formatOnFail = true: the very first time, the flash area is blank and gets
  // formatted (this can take a few seconds, once).
  if (!LittleFS.begin(/*formatOnFail=*/true)) {
    Serial.println("Log: file system FAILED - logging is off (the box still works)");
    return;
  }
  ready_ = true;

  prefs_.begin("biltonglog", /*readOnly=*/false);
  batchNo_ = prefs_.getUShort("batchNo", 0);

  Serial.printf("Log: ready, %u KB free, last batch file #%u\n",
                static_cast<unsigned>((LittleFS.totalBytes() - LittleFS.usedBytes()) / 1024),
                batchNo_);
}

void BatchLog::update(const Batch& batch, const LogValues& values) {
  if (!ready_) return;

  const Batch::Phase phase   = batch.phase();
  const Batch::Phase display = batch.displayPhase();   // drying phase under PAUSED/FAULT
  const bool running = Batch::isDrying(display);

  if (first_) {
    // First call after boot: if a batch was restored, carry on in its file.
    first_ = false;
    if (running) {
      if (batchNo_ == 0) startNewFile();   // no file to continue (shouldn't happen)
      writeRow(batch, values, "resumed");
    }
  } else if (prevDisplay_ == Batch::Phase::Ready && display != Batch::Phase::Ready) {
    startNewFile();
    // The start row says what this batch is, so a log can be read on its own.
    char note[48];
    const uint8_t p = profileIndex(batch.profile());
    if (isnan(batch.startWeightG())) snprintf(note, sizeof(note), "start %s %u%% no_weight", PROFILE_NAME[p], profileLoss(batch.profile()));
    else snprintf(note, sizeof(note), "start %s %u%% %.0fg", PROFILE_NAME[p], profileLoss(batch.profile()), batch.startWeightG());
    writeRow(batch, values, note);
  } else if (display == Batch::Phase::Ready && prevDisplay_ != Batch::Phase::Ready) {
    // Back to READY: from a running batch that's a STOP. (From DONE it's just
    // the "done" being acknowledged - DONE was already logged.)
    if (prevDisplay_ != Batch::Phase::Done) writeRow(batch, values, "stopped");
  } else if (phase != prevPhase_) {
    writeRow(batch, values, "change");
  } else if (running && values.warnings != prevWarnings_) {
    writeRow(batch, values, "warning");
  } else if (running && millis() - lastRowMs_ >= LOG_PERIOD_MS) {
    writeRow(batch, values, "");
  }

  // A one-off event (the end-of-batch zero check): its own row, in this batch's
  // file, whatever the phase - DONE included.
  if (values.event != nullptr && batchNo_ > 0) writeRow(batch, values, values.event);

  prevPhase_    = phase;
  prevDisplay_  = display;
  prevWarnings_ = values.warnings;
}

// ---------- Files ----------

void BatchLog::currentPath(char* out, size_t cap) const {
  snprintf(out, cap, "/batch_%04u.csv", batchNo_);
}

void BatchLog::startNewFile() {
  batchNo_++;
  prefs_.putUShort("batchNo", batchNo_);
  pruneOldFiles();

  char path[24];
  currentPath(path, sizeof(path));
  File f = LittleFS.open(path, FILE_WRITE);   // FILE_WRITE = create / overwrite
  if (!f) {
    Serial.printf("Log: can't create %s - logging is off\n", path);
    ready_ = false;
    return;
  }
  f.print(CSV_HEADER);
  f.close();
  Serial.printf("Log: started %s\n", path);
}

void BatchLog::writeRow(const Batch& batch, const LogValues& v, const char* note) {
  // Build the line in memory first, then write it in one go.
  // 320 bytes: the longest row (every warning on, all 11 names, a long note) is about 260.
  char line[320];
  char clock[20] = "";
  const time_t now = time(nullptr);
  if (now > CLOCK_SET_AFTER) {
    struct tm local;
    localtime_r(&now, &local);
    strftime(clock, sizeof(clock), "%Y-%m-%d %H:%M", &local);
  }
  int n = snprintf(line, sizeof(line), "%lu,%s,%s",
                   static_cast<unsigned long>(batch.batchMs() / 1000), clock,
                   Batch::phaseName(batch.phase()));

  const float   vals[]     = { v.tempC, v.aimC, v.rh, v.weightG, v.fanPct, v.fanRpm, v.heaterPct, v.lossPct, v.integrityPts, v.plateauPct };
  const uint8_t decimals[] = { 1,       1,      1,    0,         0,        0,        0,           2,         2,              1            };
  for (uint8_t i = 0; i < sizeof(vals) / sizeof(vals[0]); i++) {
    if (isnan(vals[i])) n += snprintf(line + n, sizeof(line) - n, ",");              // empty cell
    else                n += snprintf(line + n, sizeof(line) - n, ",%.*f", decimals[i], vals[i]);
  }
  n += snprintf(line + n, sizeof(line) - n, ",%s", note);

  // Active warnings after the note, space-separated (a comma would start a new cell).
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    if (v.warnings & (1 << i)) {
      const bool first = (n > 0 && line[n - 1] == ',');   // note was empty: no space before it
      n += snprintf(line + n, sizeof(line) - n, "%s%s", first ? "" : " ", WARN_NAME[i]);
    }
  }
  snprintf(line + n, sizeof(line) - n, "\n");

  char path[24];
  currentPath(path, sizeof(path));
  File f = LittleFS.open(path, FILE_APPEND);   // FILE_APPEND = add to the end
  if (!f) {
    Serial.printf("Log: can't write %s - logging is off\n", path);
    ready_ = false;
    return;
  }
  f.print(line);
  f.close();   // closing after every row = nothing lost if the power cuts out

  lastRowMs_ = millis();
  Serial.printf("Log: %s", line);
}

// Delete the oldest batch files until there's enough room for a new one.
void BatchLog::pruneOldFiles() {
  while (true) {
    unsigned oldest = UINT_MAX;
    unsigned count  = 0;
    {
      File root = LittleFS.open("/");
      for (File f = root.openNextFile(); f; f = root.openNextFile()) {
        const char* name = f.name();
        if (name[0] == '/') name++;   // some versions include the leading slash
        unsigned num = 0;
        if (sscanf(name, "batch_%u.csv", &num) == 1) {
          count++;
          if (num < oldest) oldest = num;
        }
      }
    }   // root and the file handles close here

    const size_t freeBytes = LittleFS.totalBytes() - LittleFS.usedBytes();
    if (count == 0) return;
    if (count < LOG_MAX_FILES && freeBytes >= LOG_MIN_FREE_BYTES) return;

    char path[24];
    snprintf(path, sizeof(path), "/batch_%04u.csv", oldest);
    LittleFS.remove(path);
    Serial.printf("Log: deleted oldest file %s to make room\n", path);
  }
}

// ---------- Serial Monitor helpers ----------

void BatchLog::listFiles() {
  if (!ready_) { Serial.println("Log: off"); return; }
  Serial.println("--- Log files ---");
  File root = LittleFS.open("/");
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    Serial.printf("  %-20s %7u bytes\n", f.name(), static_cast<unsigned>(f.size()));
  }
  Serial.printf("Used %u KB of %u KB\n",
                static_cast<unsigned>(LittleFS.usedBytes() / 1024),
                static_cast<unsigned>(LittleFS.totalBytes() / 1024));
}

void BatchLog::dumpCurrent() {
  if (!ready_ || batchNo_ == 0) { Serial.println("Log: no batch file yet"); return; }

  char path[24];
  currentPath(path, sizeof(path));
  File f = LittleFS.open(path, FILE_READ);
  if (!f) { Serial.printf("Log: %s not found\n", path); return; }

  Serial.printf("--- %s ---\n", path);
  while (f.available()) {
    Serial.println(f.readStringUntil('\n'));
    Watchdog::feed();   // a long file takes a while to print - keep the watchdog happy
  }
  Serial.println("--- end ---");
}
