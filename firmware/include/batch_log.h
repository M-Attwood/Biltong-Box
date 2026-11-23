// batch_log.h - records every batch to a CSV file in the board's flash.
//
// One file per batch: /batch_0001.csv, /batch_0002.csv, ...
// A row is written:
//   - when a batch starts, stops, resumes after a restart, or changes phase
//   - when a warning comes on or goes off (step 7)
//   - every LOG_PERIOD_MS while a batch is running (1 minute)
//
// Columns (fixed from day one; parts that aren't fitted yet are left empty):
//   batch_s, phase, temp_c, rh_pct, weight_g, fan_pct, heater_pct, loss_pct, integrity_pt, note
//   (loss_pct and integrity_pt were added in step 7)
// The note holds the event (start, change, ...) followed by any active
// warnings, space-separated, e.g. "change TEMP_LOW RH_HIGH".
//
// When the flash gets full, the oldest batch files are deleted.
// If the file system can't be used, logging switches itself off: the box
// keeps drying normally (logging is never allowed to stop the box working).

#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "batch.h"

// The values for one row. Anything not measured (yet) stays NAN -> empty cell.
struct LogValues {
  float tempC     = NAN;
  float rh        = NAN;
  float weightG   = NAN;   // step 4
  float fanPct    = NAN;   // step 5
  float heaterPct = NAN;   // step 6
  float lossPct      = NAN;   // step 7: % of the start weight lost
  float integrityPts = NAN;   // step 7: +- points of % lost (how far to trust it)
  uint16_t warnings = 0;   // step 7: WARN_ bit flags (warnings.h)
  const char* event = nullptr;   // a one-off note (the zero check): written as its own row
};

class BatchLog {
public:
  void begin();
  void update(const Batch& batch, const LogValues& values);   // call every loop()
  uint16_t batchNo() const { return batchNo_; }   // the current/last file: /batch_0003.csv (0 = none yet)

  // Serial Monitor helpers.
  void listFiles();
  void dumpCurrent();   // prints the current batch's file

private:
  void startNewFile();
  void writeRow(const Batch& batch, const LogValues& v, const char* note);
  void pruneOldFiles();
  void currentPath(char* out, size_t cap) const;

  bool        ready_    = false;   // file system mounted OK
  bool        first_    = true;    // first update() since boot
  Preferences prefs_;
  uint16_t    batchNo_  = 0;       // number of the current/last batch file

  Batch::Phase prevPhase_   = Batch::Phase::Ready;
  Batch::Phase prevDisplay_ = Batch::Phase::Ready;
  uint16_t     prevWarnings_ = 0;
  uint32_t     lastRowMs_   = 0;
};
