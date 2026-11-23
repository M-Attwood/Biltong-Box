// test_run.cpp - see test_run.h for the programs.

#include "test_run.h"
#include "settings.h"

// What a step does with the heater.
enum class TestKind : uint8_t {
  Share,     // open loop: heat at a SHARE of HEATER_SUSTAINED_PCT (level 0.0 - 1.0)
  Percent,   // open loop: heat at exactly `level` %, never above HEATER_MAX_PCT
  Aim,       // closed loop: the PI holds base + level x the box's reach
};

// One line of a test script.
struct TestStep {
  const char* name;      // the log note and the screen (6 characters at most)
  uint16_t    minutes;
  TestKind    kind;
  float       level;     // see TestKind
  uint8_t     fanPct;
};

namespace {
using K = TestKind;   // a short nickname, to keep the tables below readable

// Step lengths from the 2026-11-20 quick test: the real box's heavy parts settle
// in ~12 min, the pads lag a few minutes. Tried on fake boxes shaped like it, a
// 3 h tune test gave gains as good and as safe as the old 12.5 h one.
//                          name    min  kind      level  fan
constexpr TestStep TUNE_TEST[] = {
  { "base",   15, K::Share, 0.0f, 20 },   // heater off: the room reference
  { "heat",   60, K::Share, 1.0f, 20 },   // full heat: gain, time constants, pad lag
  { "fan",    30, K::Share, 1.0f, 50 },   // more air: how much heat it carries away
  { "half",   30, K::Share, 0.5f, 20 },   // fan back AND half heat: is the box linear?
  { "cool",   45, K::Share, 0.0f, 20 },   // heater off: cooling, and a 2nd room reading
};
constexpr TestStep CHECK_TEST[] = {
  { "base",   15, K::Share, 0.0f, 20 },   // heater off: the room reference
  { "aim",    60, K::Aim,   0.6f, 20 },   // setpoint step: overshoot, settling
  { "fan",    45, K::Aim,   0.6f, 45 },   // same aim, more air: does the PI recover?
  { "down",   45, K::Aim,   0.3f, 20 },   // setpoint step down
};
// A 30-minute taste of both, to prove the whole chain (menu, log, fetch,
// analysis) works before trusting it with an overnight run. Too short for real tuning.
constexpr TestStep QUICK_TEST[] = {
  { "base",    5, K::Share, 0.0f, 20 },   // heater off: a quick room reference
  { "heat",   10, K::Share, 1.0f, 20 },   // full heat (at the cap): does it warm, and how fast?
  { "aim",    10, K::Aim,   0.5f, 20 },   // the PI holds base + half the reach
  { "cool",    5, K::Share, 0.0f, 20 },   // heater off again
};

// sizeof(whole array) / sizeof(one element) = how many elements. The compiler
// works it out, so adding a step to a script needs no other change.
constexpr uint8_t TUNE_COUNT  = sizeof(TUNE_TEST)  / sizeof(TUNE_TEST[0]);
constexpr uint8_t CHECK_COUNT = sizeof(CHECK_TEST) / sizeof(CHECK_TEST[0]);
constexpr uint8_t QUICK_COUNT = sizeof(QUICK_TEST) / sizeof(QUICK_TEST[0]);

// The HEAT test's steps depend on the heater cap (20, 30, ... up to the cap),
// so it's built when chosen, into these (not constexpr: they're filled at run time).
constexpr uint8_t RAMP_MAX_STEPS = 2 + 100 / 5 + 1;   // base + up to 20 levels + cool
TestStep RAMP_TEST[RAMP_MAX_STEPS];
char     RAMP_NAMES[RAMP_MAX_STEPS][6];               // "20%", "30%", ... (the steps point at these)

uint8_t buildRamp() {
  uint8_t n = 0;
  RAMP_TEST[n++] = { "base", HEAT_RAMP_BASE_MIN, K::Share, 0.0f, 20 };
  for (uint8_t pct = HEAT_RAMP_START_PCT;
       pct <= HEATER_MAX_PCT && n < RAMP_MAX_STEPS - 1;
       pct += HEAT_RAMP_STEP_PCT) {
    snprintf(RAMP_NAMES[n], sizeof(RAMP_NAMES[n]), "%u%%", pct);
    RAMP_TEST[n] = { RAMP_NAMES[n], HEAT_RAMP_STEP_MIN, K::Percent, static_cast<float>(pct), 20 };
    n++;
  }
  RAMP_TEST[n++] = { "cool", HEAT_RAMP_COOL_MIN, K::Share, 0.0f, 20 };
  return n;
}

constexpr uint32_t MINUTE_MS = 60000UL;

// How far the heater can lift the box with no time limit, in C.
float reachC() { return BOX_LIFT_AT_100PCT_C * HEATER_SUSTAINED_PCT / 100.0f; }

// What's saved to flash so a test survives a reboot. Same idea as BatchStore:
// fixed-size fields, and a version number so an old layout is never misread.
// Version 2: the programs were renumbered (tune, check, quick, heat).
constexpr uint8_t RECORD_VERSION = 2;
struct Record {
  uint8_t  version;
  uint8_t  state;          // TestRun::State as a number
  uint8_t  program;        // TestRun::Program as a number
  uint8_t  step;
  uint8_t  heaterPct;      // for carrying on a closed-loop step smoothly
  uint8_t  reserved[3];    // padding, kept 0
  uint32_t msInStep;
  uint32_t secondsTotal;
  float    baseC;
};
static_assert(sizeof(Record) == 20, "Record layout changed - bump RECORD_VERSION");
}  // namespace

// ---------- Start, resume, stop ----------

void TestRun::begin() {
  log_.begin();
  prefs_.begin("biltongtrun", /*readOnly=*/false);

  Record r{};
  if (!prefs_.isKey("run")) return;                              // nothing saved (and no red NOT_FOUND line)
  if (prefs_.getBytesLength("run") != sizeof(Record)) return;
  prefs_.getBytes("run", &r, sizeof(Record));
  if (r.version != RECORD_VERSION || r.program > static_cast<uint8_t>(Program::Heat)) return;

  choose(static_cast<Program>(r.program));
  if (r.step >= count_) return;

  if (r.state == static_cast<uint8_t>(State::Finished)) {
    state_ = State::Finished;      // still waiting for a button press to say "seen it"
    step_  = r.step;
    Serial.printf("TEST: the %s test finished before the restart - its log is ready ('g')\n", programName());
    return;
  }
  if (r.state != static_cast<uint8_t>(State::Running)) return;

  // Carry on where it was. The power-off time isn't counted (there's no clock
  // that runs while it's off), so the step simply gets that much longer.
  const uint32_t now = millis();
  pi_.setTuning(live.heaterKp, live.heaterTiMin * 60.0f);   // the gains as set now (Under the hood page)
  state_        = State::Running;
  baseC_        = r.baseC;
  startMs_      = now - r.secondsTotal * 1000UL;
  heaterPct_    = r.heaterPct;
  enterStep(r.step);
  stepStartMs_  = now - r.msInStep;
  lastSampleMs_ = now;
  lastSaveMs_   = now;
  note_         = "resumed";
  if (steps_[step_].kind == TestKind::Aim) pi_.startFrom(r.heaterPct);
  Serial.printf("TEST: RESUMED after restart - %s test, step %u/%u '%s', %u min left in it\n",
                programName(), stepNumber(), count_, stepName(), minutesLeft());
}

void TestRun::choose(Program p) {
  program_ = p;
  switch (p) {
    case Program::Tune:  steps_ = TUNE_TEST;  count_ = TUNE_COUNT;  break;
    case Program::Check: steps_ = CHECK_TEST; count_ = CHECK_COUNT; break;
    case Program::Quick: steps_ = QUICK_TEST; count_ = QUICK_COUNT; break;
    case Program::Heat:  steps_ = RAMP_TEST;  count_ = buildRamp(); break;
  }
}

bool TestRun::start(Program p) {
  choose(p);

  uint32_t totalMin = 0;
  for (uint8_t i = 0; i < count_; i++) totalMin += steps_[i].minutes;

  // The settings go at the top of the file, for the PC script.
  char settings[128];
  snprintf(settings, sizeof(settings),
           "# biltong test,program=%s,heater_cap=%u,kp=%.2f,ti_s=%.0f,lift_at_100=%.2f",
           programName(), HEATER_SUSTAINED_PCT, live.heaterKp, live.heaterTiMin * 60.0f, BOX_LIFT_AT_100PCT_C);
  if (!log_.open(settings)) {
    Serial.println("TEST: can't open a log file - not started");
    return false;
  }

  Serial.printf("TEST: %s test started - %u steps, %.1f h\n", programName(), count_, totalMin / 60.0f);
  Serial.printf("TEST: full-heat steps run at %u %% - the most with no time limit - so the limits never cut in\n",
                HEATER_SUSTAINED_PCT);

  pi_.setTuning(live.heaterKp, live.heaterTiMin * 60.0f);   // the check test checks the LIVE gains
  state_        = State::Running;
  startMs_      = millis();
  lastSampleMs_ = startMs_;
  samples_      = 0;
  tempAvg_.clear(); rhAvg_.clear(); gramsAvg_.clear(); baseAvg_.clear();
  baseC_     = NAN;
  heaterPct_ = 0;
  enterStep(0);
  note_ = "start base";
  save();
  return true;
}

void TestRun::stop(const char* why) {
  if (state_ != State::Running) return;
  char note[64];
  snprintf(note, sizeof(note), "stopped (%s)", why);
  log_.writeNote(secondsIn(), note);
  Serial.printf("TEST: %s test %s at step %u/%u\n", programName(), note, stepNumber(), count_);
  state_     = State::Idle;
  heaterPct_ = 0;
  fanPct_    = 0;
  save();
}

void TestRun::finish() {
  log_.writeNote(secondsIn(), "end");
  Serial.printf("TEST: %s test FINISHED. Plug in the laptop and fetch the log ('g')\n", programName());
  state_     = State::Finished;
  heaterPct_ = 0;
  fanPct_    = 0;
  save();
}

void TestRun::acknowledge() {
  if (state_ != State::Finished) return;
  state_ = State::Idle;
  save();
}

void TestRun::forget() {
  if (state_ == State::Running) stop("reset");   // notes it in the log first
  state_ = State::Idle;
  prefs_.remove("run");                           // nothing left to resume after a reboot
}

void TestRun::save() {
  Record r{};
  r.version      = RECORD_VERSION;
  r.state        = static_cast<uint8_t>(state_);
  r.program      = static_cast<uint8_t>(program_);
  r.step         = step_;
  r.heaterPct    = heaterPct_;
  r.msInStep     = millis() - stepStartMs_;
  r.secondsTotal = secondsIn();
  r.baseC        = baseC_;
  prefs_.putBytes("run", &r, sizeof(Record));
  lastSaveMs_ = millis();
}

// ---------- Every loop ----------

void TestRun::update(const TestInputs& in) {
  if (state_ != State::Running) return;
  const uint32_t now = millis();
  const TestStep& s = steps_[step_];
  const uint32_t inStepMs = now - stepStartMs_;

  // 1. This step's time is up: next step, or the end.
  if (inStepMs >= s.minutes * MINUTE_MS) {
    if (step_ == 0) {
      // Leaving the base step: its last 10 minutes give the base temperature.
      baseC_ = baseAvg_.mean();
      if (isnan(baseC_)) { stop("no temperature in the base step"); return; }
      Serial.printf("TEST: base temperature %.2f C (heater off)\n", baseC_);
    }
    if (step_ + 1 >= count_) { finish(); return; }
    enterStep(step_ + 1);
    save();
  }

  // 2. A sample a second. In the base step's last 10 min, it also counts towards the base.
  if (now - lastSampleMs_ >= CONTROL_SAMPLE_MS) {
    lastSampleMs_ = now;
    samples_++;
    if (in.climateOk) {
      tempAvg_.add(in.tempC);
      rhAvg_.add(in.rh);
      // The base window: the step's last TEST_BASE_AVG_MIN minutes, or its second
      // half if the step is shorter than twice that. (Subtracting 10 from a 5-minute
      // step would go below zero - and in unsigned maths that wraps to a huge number.)
      const uint16_t windowMin  = min<uint16_t>(TEST_BASE_AVG_MIN, s.minutes / 2);
      const bool     baseWindow = step_ == 0 && inStepMs >= (s.minutes - windowMin) * MINUTE_MS;
      if (baseWindow) baseAvg_.add(in.tempC);
    }
    if (!isnan(in.grams)) gramsAvg_.add(in.grams);
  }

  // Save our place every minute, so a power cut loses at most a minute.
  if (now - lastSaveMs_ >= SAVE_PERIOD_MS) save();

  // 3. Every 10 samples: closed loop -> one PI step; then one log row.
  if (samples_ < TEST_ROW_SAMPLES) return;
  samples_ = 0;
  const float avgC = tempAvg_.mean();   // NAN if the sensor gave nothing

  if (steps_[step_].kind == TestKind::Aim && !isnan(avgC)) {
    const float dtS = TEST_ROW_SAMPLES * CONTROL_SAMPLE_MS / 1000.0f;
    pi_.update(aimC_, avgC, dtS, in.heaterAllowed);
    heaterPct_ = static_cast<uint8_t>(lroundf(pi_.output()));
  }

  TestRow row;
  row.tS        = secondsIn();
  row.step      = stepNumber();
  row.heaterCmd = heaterPct_;
  row.heaterPct = in.heaterApplied;
  row.fanPct    = in.fanPct;
  row.rpm       = in.fanRpm;
  row.tempC     = avgC;
  row.rh        = rhAvg_.mean();
  row.grams     = gramsAvg_.mean();
  row.aimC      = aimC_;
  row.note      = note_;
  log_.write(row);

  note_ = "";
  tempAvg_.clear();
  rhAvg_.clear();
  gramsAvg_.clear();
}

void TestRun::enterStep(uint8_t i) {
  const bool wasClosed = steps_[step_].kind == TestKind::Aim && step_ != i;   // false at the start / a resume
  step_        = i;
  stepStartMs_ = millis();

  const TestStep& s = steps_[i];
  fanPct_ = s.fanPct;
  if (s.kind == TestKind::Aim) {
    aimC_ = baseC_ + s.level * reachC();
    // Coming from an open-loop step: start the PI from the heat we have now.
    if (!wasClosed) pi_.startFrom(heaterPct_);
    Serial.printf("TEST: step %u/%u '%s' - aim %.2f C (base %.2f + %.0f %% of %.1f C reach), fan %u %%, %u min\n",
                  stepNumber(), count_, s.name, aimC_, baseC_, s.level * 100.0f, reachC(), fanPct_, s.minutes);
  } else {
    aimC_ = NAN;
    if (s.kind == TestKind::Percent) heaterPct_ = static_cast<uint8_t>(min<long>(lroundf(s.level), HEATER_MAX_PCT));
    else                             heaterPct_ = static_cast<uint8_t>(lroundf(s.level * HEATER_SUSTAINED_PCT));
    Serial.printf("TEST: step %u/%u '%s' - heater %u %%, fan %u %%, %u min\n",
                  stepNumber(), count_, s.name, heaterPct_, fanPct_, s.minutes);
  }
  note_ = s.name;   // the first row of each step is labelled with its name
}

// ---------- For the screen ----------

const char* TestRun::programName() const {
  switch (program_) {
    case Program::Tune:  return "tune";
    case Program::Check: return "check";
    case Program::Quick: return "quick";
    case Program::Heat:  return "heat";
  }
  return "?";
}

const char* TestRun::stepName() const {
  return (state_ == State::Running && steps_) ? steps_[step_].name : "";
}

uint16_t TestRun::minutesLeft() const {
  if (state_ != State::Running) return 0;
  const uint32_t elapsedMin = (millis() - stepStartMs_) / MINUTE_MS;
  const uint16_t total      = steps_[step_].minutes;
  return elapsedMin >= total ? 0 : total - elapsedMin;
}
