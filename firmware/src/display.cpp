// display.cpp - see display.h for the screens.

#include "display.h"
#include "config.h"
#include "faults.h"
#include "warnings.h"

using Phase = Batch::Phase;

namespace {
constexpr int WIDTH = 32;   // after rotating: the screen stands upright

// The fonts (U8g2 names). "_tr" = transparent, reduced to plain ASCII (small in flash).
const uint8_t* const FONT_SMALL = u8g2_font_5x7_tr;    // 5 px per character: 6 across
const uint8_t* const FONT_BIG   = u8g2_font_7x14B_tr;  // 7 px per character: 4 across

// Short labels that fit 6 characters.
const char* phaseLabel(const DisplayData& d) {
  switch (d.phase) {
    case Phase::Ready:     return "READY";
    case Phase::Drying1:   return "DRY 1";
    case Phase::Drying2:   return "DRY 2";
    case Phase::Finishing: return "FINISH";
    case Phase::Done:      return "DONE";
    case Phase::Paused:    return "PAUSED";
    case Phase::Fault:     return "FAULT";
  }
  return "?";
}

const char* profileShort(Profile p) {
  switch (p) {
    case Profile::Wet:    return "WET";
    case Profile::Medium: return "MED";
    case Profile::Dry:    return "DRY";
  }
  return "?";
}

// Each warning / fault as two short words, one per line. Indexed by bit / fault number.
constexpr const char* WARN_WORDS[][2] = {   // [] = "count them for me"; the assert below checks
  { "TEMP",  "LOW"  }, { "TEMP", "HIGH" }, { "AIR", "DAMP" }, { "RH", "LOW" }, { "MOULD", "RISK" },
  { "NO",    "WEIGHT" }, { "WEIGHT", "JUMP" }, { "WEIGHT", "POOR" }, { "SCALE", "DRIFT" }, { "SLOW", "DRYING" },
  { "GOAL",  "HIGH" },
};
static_assert(sizeof(WARN_WORDS) / sizeof(WARN_WORDS[0]) == WARN_COUNT, "one pair of words per warning");
const char* faultWord(uint8_t code, uint8_t line) {
  switch (code) {
    case FAULT_TEMP_SENSOR: return line == 0 ? "SENSOR" : "GONE";
    case FAULT_FAN_STALL:   return line == 0 ? "FAN"    : "STALL";
    case FAULT_OVER_TEMP:   return line == 0 ? "TOO"    : "HOT";
    default:                return line == 0 ? "CODE"   : "?";
  }
}

// Count the bits that are on: how many warnings are active.
uint8_t countBits(uint16_t x) {
  uint8_t n = 0;
  for (; x != 0; x >>= 1) n += x & 1;   // look at the lowest bit, then shift the next one down
  return n;
}
}  // namespace

// ---------- Set-up and health ----------

void Display::begin(TwoWire& bus) {
  bus_ = &bus;
  // This screen's U8g2 default is 400 kHz. The bus is shared with the SHT41
  // over a ~40 cm lead, so keep everything at the 100 kHz main.cpp chose.
  u8g2_.setBusClock(100000);
  u8g2_.setI2CAddress(OLED_I2C_ADDRESS * 2);   // U8g2 wants the 8-bit form (address shifted left)

  present_ = probe();
  if (present_) {
    seen_ = true;
    init();
    Serial.println("Display: found");
  } else {
    Serial.println("Display: MISSING (not connected?) - carrying on without it");
  }
  lastPressMs_ = millis();
}

bool Display::probe() {
  // An empty write: a device that's there answers with an ACK (endTransmission() == 0).
  bus_->beginTransmission(OLED_I2C_ADDRESS);
  return bus_->endTransmission() == 0;
}

void Display::init() {
  u8g2_.begin();   // the OLED's start-up commands (it forgets them if it loses power)
  u8g2_.setDisplayRotation(DISPLAY_UPSIDE_DOWN ? U8G2_R3 : U8G2_R1);   // 90 or 270 degrees
  u8g2_.setFontMode(1);       // transparent: only the letters' own pixels are drawn
  u8g2_.setFontPosTop();      // y = the TOP of the text, so lines stack simply
}

// ---------- Button ----------

void Display::nextScreen() {
  screen_ = static_cast<Screen>((static_cast<uint8_t>(screen_) + 1) % SCREEN_COUNT);
  lastPressMs_ = millis();
  lastDrawMs_  = 0;   // redraw straight away, so the press feels instant
}

void Display::showMain() {
  screen_      = Screen::Main;
  lastPressMs_ = millis();
  lastDrawMs_  = 0;
}

// ---------- Every loop ----------

void Display::update(const DisplayData& d) {
  const uint32_t now = millis();

  // Something new went wrong? Jump to Alerts. "d.warnings & ~prevWarnings_"
  // keeps only the bits that are on now but weren't before.
  const uint8_t fault     = d.phase == Phase::Fault ? d.faultCode : 0;
  // A notice (warnings.h) doesn't jump: worth knowing, nothing to fix.
  const bool    newAlert  = (d.warnings & ~prevWarnings_ & ~WARN_NOTICES) != 0 || (fault != 0 && fault != prevFault_);
  prevWarnings_ = d.warnings;
  prevFault_    = fault;
  if (newAlert) {
    screen_      = Screen::Alerts;
    lastPressMs_ = now;
    lastDrawMs_  = 0;
  }

  // Back to Main a while after the last press.
  if (screen_ != Screen::Main && now - lastPressMs_ >= DISPLAY_RETURN_MS) screen_ = Screen::Main;

  if (lastDrawMs_ != 0 && now - lastDrawMs_ < DISPLAY_REFRESH_MS) return;
  lastDrawMs_ = now == 0 ? 1 : now;   // 0 means "draw now", so never store it

  // Still there? Unplugged -> skip drawing. Back -> set it up again.
  const bool here = probe();
  if (here != present_) {
    present_ = here;
    if (here) {
      init();
      Serial.printf("Display: %s\n", seen_ ? "back online" : "found");
      seen_ = true;
    } else {
      Serial.println("Display: MISSING - carrying on without it");
    }
  }
  if (!present_) return;

  u8g2_.clearBuffer();   // start from a blank picture in RAM
  y_ = 0;
  switch (screen_) {
    case Screen::Main:
      if      (d.startFlow != 0)                            drawStartFlow(d);
      else if (d.menuActive)                                drawMenu(d);
      else if (d.testState == TestRun::State::Running)      drawTest(d);
      else if (d.testState == TestRun::State::Finished)     drawTestDone(d);
      else if (d.dryingPhase == Phase::Ready)               drawReady(d);
      else if (d.phase == Phase::Done)                      drawDone(d);
      else                                                  drawMain(d);
      break;
    case Screen::HeatFan: drawHeatFan(d); break;
    case Screen::Weight:  drawWeight(d);  break;
    case Screen::Alerts:  drawAlerts(d);  break;
  }
  drawPageDots();
  u8g2_.sendBuffer();    // send the whole picture to the OLED (~50 ms at 100 kHz)
}

// ---------- The screens ----------

void Display::drawMain(const DisplayData& d) {
  char buf[12];   // room for any one line, plus the end-of-text marker

  text(phaseLabel(d));
  rule();

  // Air temperature (big), and the aim under it.
  if (d.climateOk) snprintf(buf, sizeof(buf), "%.1f", d.tempC);
  else             snprintf(buf, sizeof(buf), "--.-");
  big(buf);
  if (d.targets) { snprintf(buf, sizeof(buf), ">%.1f", d.targets->tempC); text(buf); }
  else           gap(8);
  rule();

  // Humidity (big), and the band under it.
  if (d.climateOk) snprintf(buf, sizeof(buf), "%.0f%%", d.rh);   // %% prints a single %
  else             snprintf(buf, sizeof(buf), "--%%");
  big(buf);
  if (d.targets) { snprintf(buf, sizeof(buf), "%.0f-%.0f", d.targets->rhLow, d.targets->rhHigh); text(buf); }
  else           gap(8);
  rule();

  // Weight lost (big), against the profile's goal. "timed" if running on time.
  if (!isnan(d.lossPct)) snprintf(buf, sizeof(buf), "%.0f%%", d.lossPct);
  else                   snprintf(buf, sizeof(buf), "--%%");
  big(buf);
  if (Batch::isDrying(d.phase) && !d.byWeight) text("timed");   // this phase ends on time
  else { snprintf(buf, sizeof(buf), "/%u %c", profileLoss(d.profile), d.grade); text(buf); }   // goal, then the integrity grade
  rule();

  // Batch time, the speed-up if on, then a badge for any trouble.
  snprintf(buf, sizeof(buf), "%.1fh", d.batchHours);
  text(buf);
  if (d.speed != 1) { snprintf(buf, sizeof(buf), "x%u", d.speed); text(buf); }

  if (d.phase == Phase::Fault) {
    snprintf(buf, sizeof(buf), "F%u", d.faultCode);
    badge(buf);
  } else if ((d.warnings & ~WARN_NOTICES) != 0) {   // notices aren't counted
    snprintf(buf, sizeof(buf), "!%u", countBits(d.warnings & ~WARN_NOTICES));
    badge(buf);
  }
}

void Display::drawReady(const DisplayData& d) {
  char buf[12];

  text(phaseLabel(d));
  rule();

  big(profileShort(d.profile));   // the chosen profile...
  text("lose");
  snprintf(buf, sizeof(buf), "%u%%", profileLoss(d.profile));
  text(buf);                      // ...and its goal
  rule();

  if (d.climateOk) {
    snprintf(buf, sizeof(buf), "%.1f", d.tempC); big(buf);
    snprintf(buf, sizeof(buf), "%.0f%%", d.rh);  big(buf);
  } else {
    big("--.-");
    big("--%");
  }
  rule();

  text("short:");
  text("prof.");
  text("long:");
  text("START");
}

void Display::drawHeatFan(const DisplayData& d) {
  char buf[12];

  text("HEAT");
  snprintf(buf, sizeof(buf), "%u%%", d.heaterPct);
  big(buf);
  if (d.heaterBlocked)    text("BLOCK");
  else if (isnan(d.aimC)) text("room");     // this phase doesn't heat
  else { snprintf(buf, sizeof(buf), "to%.1f", d.aimC); text(buf); }   // what it aims for
  rule();

  text("FAN");
  snprintf(buf, sizeof(buf), "%u%%", d.fanPct);
  big(buf);
  snprintf(buf, sizeof(buf), "%ur", d.fanRpm);
  text(buf);
  rule();

  badge(d.mode);   // AUTO / MANUAL / TEST
}

// The test menu (5 quick presses in READY). ">" marks the current choice.
void Display::drawMenu(const DisplayData& d) {
  static const char* const ITEMS[5] = { "heat", "quick", "tune", "check", "back" };   // same order as main.cpp
  char buf[12];

  text("TESTS");
  rule();
  for (uint8_t i = 0; i < 5; i++) {
    snprintf(buf, sizeof(buf), "%c%s", i == d.menuChoice ? '>' : ' ', ITEMS[i]);
    text(buf);
  }
  rule();
  text("short:");
  text("next");
  text("long:");
  text("go");
}

// A tuning test is running: which one, which step, time left, then the readings.
void Display::drawTest(const DisplayData& d) {
  char buf[12];

  text("TEST");
  rule();
  text(d.testProgram);
  snprintf(buf, sizeof(buf), "%u/%u", d.testStep, d.testSteps);
  text(buf);
  text(d.testStepName);
  snprintf(buf, sizeof(buf), "%um", d.testMinLeft);   // minutes left in this step
  text(buf);
  rule();

  if (d.climateOk) snprintf(buf, sizeof(buf), "%.1f", d.tempC);
  else             snprintf(buf, sizeof(buf), "--.-");
  big(buf);
  if (!isnan(d.testAimC)) { snprintf(buf, sizeof(buf), ">%.1f", d.testAimC); text(buf); }
  else                    gap(8);
  rule();

  snprintf(buf, sizeof(buf), "H %u%%", d.heaterPct);
  text(buf);
  snprintf(buf, sizeof(buf), "F %u%%", d.fanPct);
  text(buf);
}

// The two-press start: what to do, the live weight, and how still it is.
void Display::drawStartFlow(const DisplayData& d) {
  char buf[12];
  // 1 empty?, 2 zeroing, 3 hang?, 4 weighing, 5 zeroing stuck, 6 weighing stuck
  const bool stuck   = (d.startFlow == 5 || d.startFlow == 6);   // not still after 5 min
  const bool waiting = (d.startFlow == 2 || d.startFlow == 4 || stuck);
  const bool zero    = (d.startFlow <= 2 || d.startFlow == 5);

  text(zero ? "ZERO" : "WEIGH");
  rule();
  if (stuck) {
    text("not");
    text("still");
    text("yet");
    gap(8);
  } else if (waiting) {
    text("keep");
    text("still");
    text("...");
    gap(8);
  } else if (d.startFlow == 1) {
    text("empty");
    text("rack,");
    text("then");
    text("press");
  } else {
    text("hang");
    text("meat,");
    text("then");
    text("press");
  }
  rule();

  // The live weight, big, so you can see it settle.
  if (!isnan(d.nowG)) snprintf(buf, sizeof(buf), "%.0f", d.nowG);
  else                snprintf(buf, sizeof(buf), "--");
  big(buf);
  text("g");
  if (waiting) {   // how far apart the recent 20-s averages are: still at <= 2 g
    if (isnan(d.stillSpread)) snprintf(buf, sizeof(buf), "wait");
    else                      snprintf(buf, sizeof(buf), "+-%.1f", d.stillSpread / 2.0f);
    text(buf);
  }
  rule();
  if (stuck) {
    text("short:");
    text("use it");
    text("long:");
    text("timed");
  } else {
    text("long:");
    text("cancel");
  }
}

// DONE: the final % lost, then the end-of-batch zero check - a hint to unload
// until the empty rack has been weighed, then its result and the real % lost.
void Display::drawDone(const DisplayData& d) {
  char buf[12];

  text(phaseLabel(d));
  rule();

  // The final % lost (big), against the goal and the integrity grade.
  if (!isnan(d.lossPct)) snprintf(buf, sizeof(buf), "%.0f%%", d.lossPct);
  else                   snprintf(buf, sizeof(buf), "--%%");
  big(buf);
  snprintf(buf, sizeof(buf), "/%u %c", profileLoss(d.profile), d.grade);
  text(buf);
  rule();

  if (isnan(d.endZeroG)) {
    if (!isnan(d.startG)) {   // a weighed batch: the check is waiting for an empty rack
      text("unload");
      text("to");
      text("check");
      text("zero");
    }
  } else {
    text("zero");
    snprintf(buf, sizeof(buf), "%+.0fg", d.endZeroG);
    text(buf);
    if (fabsf(d.endZeroG) > END_ZERO_WARN_G) badge("DRIFT");
    else                                     text("OK");
    if (!isnan(d.realLossPct)) {
      gap(4);
      text("real");
      snprintf(buf, sizeof(buf), "%.1f%%", d.realLossPct);
      text(buf);
    }
  }
  rule();
  text("long:");
  text("READY");
}

// A test has finished: tell whoever walks past what to do next.
void Display::drawTestDone(const DisplayData& d) {
  text("TEST");
  text(d.testProgram);
  rule();
  big("DONE");
  rule();
  text("plug");
  text("in USB");
  text("then");
  text("'g'");
  rule();
  text("press:");
  text("clear");
}

void Display::drawWeight(const DisplayData& d) {
  char buf[12];

  text("WEIGHT");
  rule();

  text("start");
  if (!isnan(d.startG)) snprintf(buf, sizeof(buf), "%.0fg", d.startG); else snprintf(buf, sizeof(buf), "--");
  text(buf);
  gap(3);

  text("now");
  if (!isnan(d.nowG)) snprintf(buf, sizeof(buf), "%.0fg", d.nowG); else snprintf(buf, sizeof(buf), "--");
  text(buf);
  gap(3);

  // The weight it'll stop at: start x (1 - goal).
  text("done@");
  const float goal = profileLoss(d.profile);
  if (!isnan(d.startG)) snprintf(buf, sizeof(buf), "%.0fg", d.startG * (1.0f - goal / 100.0f));
  else                  snprintf(buf, sizeof(buf), "--");
  text(buf);
  rule();

  if (Batch::isDrying(d.phase)) text(d.byWeight ? "by wt" : "timed");
  // How far to trust the % lost: +- points, and the grade in words.
  if (!isnan(d.integrityPts)) {
    snprintf(buf, sizeof(buf), "+-%.1f", d.integrityPts);
    text(buf);
    text(d.grade == 'G' ? "GOOD" : d.grade == 'F' ? "FAIR" : "POOR");
  }
}

void Display::drawAlerts(const DisplayData& d) {
  text("ALERTS");
  rule();

  bool any = false;
  if (d.phase == Phase::Fault) {
    any = true;
    badge("FAULT");
    text(faultWord(d.faultCode, 0));
    text(faultWord(d.faultCode, 1));
    rule();
  }
  for (uint8_t i = 0; i < WARN_COUNT; i++) {
    if (!(d.warnings & (1 << i))) continue;
    any = true;
    text(WARN_WORDS[i][0]);
    text(WARN_WORDS[i][1]);
    rule();
  }
  if (!any) text("none");
}

// Four small squares at the bottom: filled = the screen you're on.
void Display::drawPageDots() {
  const uint8_t current = static_cast<uint8_t>(screen_);
  for (uint8_t i = 0; i < SCREEN_COUNT; i++) {
    const int x = 3 + i * 7;
    if (i == current) u8g2_.drawBox(x, 123, 4, 4);
    else              u8g2_.drawFrame(x, 123, 4, 4);
  }
}

// ---------- Line helpers ----------

void Display::text(const char* s) {
  u8g2_.setFont(FONT_SMALL);
  u8g2_.drawStr(1, y_, s);
  y_ += 8;
}

void Display::big(const char* s) {
  u8g2_.setFont(FONT_BIG);
  u8g2_.drawStr(1, y_, s);
  y_ += 15;
}

void Display::badge(const char* s) {
  u8g2_.setFont(FONT_SMALL);
  const int w = u8g2_.getStrWidth(s) + 3;
  y_ += 1;
  u8g2_.drawBox(0, y_, w, 9);   // a white box...
  u8g2_.setDrawColor(0);        // ...then draw in black...
  u8g2_.drawStr(2, y_ + 1, s);
  u8g2_.setDrawColor(1);        // ...and back to white for everything else
  y_ += 11;
}

void Display::rule() {
  u8g2_.drawHLine(0, y_ + 1, WIDTH);
  y_ += 4;
}
