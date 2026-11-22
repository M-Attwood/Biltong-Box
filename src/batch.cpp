// batch.cpp - see batch.h for the state diagram.

#include "batch.h"

void Batch::begin() {
  lastUpdate_ = millis();
  Serial.printf("Batch: %s, profile %s\n", phaseName(phase_), PROFILE_NAME[profileIndex(profile_)]);
}

void Batch::update() {
  // Work out how much time passed since the last call. On the bench, 's'
  // makes the batch clocks run speed_ times faster than real time.
  const uint32_t now = millis();
  const uint32_t dt  = (now - lastUpdate_) * speed_;
  lastUpdate_ = now;

  // The batch clock runs for the whole batch, pauses and faults included
  // (displayPhase() is the drying phase underneath a PAUSED / FAULT).
  if (isDrying(displayPhase())) batchMs_ += dt;

  // The phase timer only counts while actually drying. PAUSED and FAULT simply don't
  // add time, so the phase timer "freezes" without any extra bookkeeping.
  if (isDrying(phase_)) phaseMs_ += dt;
}

// ---------- Commands ----------

void Batch::selectNextProfile() {
  if (phase_ != Phase::Ready) return;
  profile_ = nextProfile(profile_);
  Serial.printf("Profile: %s (target %u%% weight loss)\n",
                PROFILE_NAME[profileIndex(profile_)], PROFILE_LOSS[profileIndex(profile_)]);
}

void Batch::selectProfile(Profile p) {
  if (phase_ != Phase::Ready || p == profile_) return;
  profile_ = p;
  Serial.printf("Profile: back to %s\n", PROFILE_NAME[profileIndex(profile_)]);
}

void Batch::start() {
  if (phase_ != Phase::Ready) return;
  Serial.printf("START - profile %s\n", PROFILE_NAME[profileIndex(profile_)]);
  phaseMs_      = 0;
  batchMs_      = 0;
  startWeightG_ = NAN;   // the two-press start sets it (main.cpp), straight after start()
  startTempC_   = NAN;
  weigh_        = WeighTotals{};   // all back to 0
  enter(Phase::Drying1);
}

void Batch::stop() {
  if (phase_ == Phase::Ready) return;
  faultCode_    = 0;
  phaseMs_      = 0;
  startWeightG_ = NAN;
  startTempC_   = NAN;
  weigh_        = WeighTotals{};
  enter(Phase::Ready);
}

void Batch::advance() {
  // Only from a running drying phase - never while PAUSED or in a FAULT.
  Phase next;
  switch (phase_) {
    case Phase::Drying1:   next = Phase::Drying2;   break;
    case Phase::Drying2:   next = Phase::Finishing; break;
    case Phase::Finishing: next = Phase::Done;      break;
    default:               return;
  }
  phaseMs_ = 0;
  enter(next);
}

void Batch::pause() {
  if (!isDrying(phase_)) return;
  resumeTo_ = phase_;
  enter(Phase::Paused);
}

void Batch::resume() {
  if (phase_ != Phase::Paused) return;
  enter(resumeTo_);   // phaseMs_ was frozen, so it carries on where it left off
}

void Batch::fault(uint8_t code) {
  if (phase_ == Phase::Fault) return;
  // If we were PAUSED, resumeTo_ already holds the drying phase - keep it.
  if (phase_ != Phase::Paused) resumeTo_ = phase_;
  faultCode_ = code;
  Serial.printf("FAULT %u\n", code);
  enter(Phase::Fault);
}

void Batch::clearFault() {
  if (phase_ != Phase::Fault) return;
  faultCode_ = 0;
  enter(resumeTo_);
}

// ---------- Queries ----------

Batch::Phase Batch::displayPhase() const {
  return (phase_ == Phase::Paused || phase_ == Phase::Fault) ? resumeTo_ : phase_;
}

bool Batch::isDrying(Phase p) {
  return p == Phase::Drying1 || p == Phase::Drying2 || p == Phase::Finishing;
}

const char* Batch::phaseName(Phase p) {
  switch (p) {
    case Phase::Ready:     return "READY";
    case Phase::Drying1:   return "DRYING 1";
    case Phase::Drying2:   return "DRYING 2";
    case Phase::Finishing: return "FINISHING";
    case Phase::Done:      return "DONE";
    case Phase::Paused:    return "PAUSED";
    case Phase::Fault:     return "FAULT";
  }
  return "?";
}

// ---------- Saving / power-cut resume ----------

Batch::Snapshot Batch::snapshot() const {
  // displayPhase() turns PAUSED / FAULT into the drying phase underneath.
  return Snapshot{ displayPhase(), profile_, phaseMs_, batchMs_, startWeightG_, startTempC_, weigh_ };
}

void Batch::restore(const Snapshot& s) {
  profile_ = s.profile;

  const bool resumable = isDrying(s.phase) || s.phase == Phase::Done;
  if (!resumable) {
    Serial.printf("Batch: restored profile %s\n", PROFILE_NAME[profileIndex(profile_)]);
    return;   // was READY: nothing to resume
  }

  phase_        = s.phase;
  resumeTo_     = s.phase;
  phaseMs_      = s.phaseMs;
  batchMs_      = s.batchMs;
  startWeightG_ = s.startWeightG;
  startTempC_   = s.startTempC;
  weigh_        = s.weigh;
  lastUpdate_   = millis();   // don't count the time the power was off
  Serial.printf("Batch: RESUMED after restart - %s, profile %s, %.1f s into the phase\n",
                phaseName(phase_), PROFILE_NAME[profileIndex(profile_)], phaseMs_ / 1000.0);
  if (!isnan(startWeightG_)) Serial.printf("Batch: start weight %.0f g at %.1f C\n", startWeightG_, startTempC_);
}

// ---------- Internal ----------

void Batch::enter(Phase next) {
  Serial.printf("[%7.1f s] %s -> %s\n", millis() / 1000.0, phaseName(phase_), phaseName(next));
  phase_ = next;
}
