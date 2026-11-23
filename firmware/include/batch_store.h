// batch_store.h - saves the batch to flash, so a power cut doesn't lose it.
//
// Uses the ESP32's NVS ("non-volatile storage"): a small key-value area in
// flash that survives power-off and re-uploads of the code.
//
// When it saves:
//   - straight away when the phase, profile or start weight changes
//   - every SAVE_PERIOD_MS while drying, to keep the phase time and the
//     weighing's running totals up to date
//     (so a power cut loses at most that much time - a minute out of days)
//   - never if nothing changed (flash wears out with too many writes)

#pragma once
#include <Arduino.h>
#include <Preferences.h>
#include "batch.h"

class BatchStore {
public:
  void begin();                                // open the storage area
  bool load(Batch::Snapshot& out);             // true if a valid saved batch was found
  void update(const Batch& batch);             // call every loop(); saves when needed
  void saveNow(const Batch& batch) { save(batch.snapshot()); }   // before a planned restart (an update)

private:
  void save(const Batch::Snapshot& s);

  Preferences     prefs_;
  Batch::Snapshot lastSaved_{ Batch::Phase::Ready, Profile::Medium, 0, 0, NAN, NAN };
  uint32_t        lastSaveMs_ = 0;
};
