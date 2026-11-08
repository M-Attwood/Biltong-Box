// batch_store.cpp - see batch_store.h for the behaviour.

#include "batch_store.h"
#include "config.h"

namespace {
constexpr const char* NVS_NAMESPACE = "biltong";   // our own area inside NVS
constexpr const char* KEY_BATCH     = "batch";

// What's actually written to flash. Fixed-size fields only, so the layout
// never changes by accident. Bump VERSION whenever this struct changes:
// old saves with a different version are then ignored instead of misread.
constexpr uint8_t RECORD_VERSION = 1;

struct Record {
  uint8_t  version;
  uint8_t  phase;     // Batch::Phase as a number
  uint8_t  profile;   // Profile as a number
  uint8_t  reserved;  // padding, kept 0
  uint32_t phaseMs;
};
static_assert(sizeof(Record) == 8, "Record layout changed - bump RECORD_VERSION");
}  // namespace

void BatchStore::begin() {
  prefs_.begin(NVS_NAMESPACE, /*readOnly=*/false);
}

bool BatchStore::load(Batch::Snapshot& out) {
  Record r{};
  if (prefs_.getBytesLength(KEY_BATCH) != sizeof(Record)) return false;   // nothing saved
  prefs_.getBytes(KEY_BATCH, &r, sizeof(Record));

  // Reject anything that doesn't make sense, rather than trusting it.
  if (r.version != RECORD_VERSION) return false;
  if (r.phase > static_cast<uint8_t>(Batch::Phase::Fault)) return false;
  if (r.profile >= PROFILE_COUNT) return false;

  out.phase   = static_cast<Batch::Phase>(r.phase);
  out.profile = static_cast<Profile>(r.profile);
  out.phaseMs = r.phaseMs;
  lastSaved_  = out;   // what's in flash right now
  return true;
}

void BatchStore::update(const Batch& batch) {
  const Batch::Snapshot now = batch.snapshot();

  const bool changed = now.phase != lastSaved_.phase || now.profile != lastSaved_.profile;
  const bool timeDue = Batch::isDrying(now.phase)
                    && now.phaseMs != lastSaved_.phaseMs
                    && millis() - lastSaveMs_ >= SAVE_PERIOD_MS;

  if (changed || timeDue) save(now);
}

void BatchStore::save(const Batch::Snapshot& s) {
  const Record r{
    RECORD_VERSION,
    static_cast<uint8_t>(s.phase),
    static_cast<uint8_t>(s.profile),
    0,
    s.phaseMs,
  };
  prefs_.putBytes(KEY_BATCH, &r, sizeof(Record));
  lastSaved_  = s;
  lastSaveMs_ = millis();
  Serial.printf("Saved: %s, %.0f s into the phase\n", Batch::phaseName(s.phase), s.phaseMs / 1000.0);
}
