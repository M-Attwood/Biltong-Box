// display.h - the 0.91" OLED (SSD1306, 128 x 32) standing upright, so we draw
// on a 32 px wide x 128 px tall canvas. Four screens; a short button press
// pages through them (except in READY, where a short press picks the profile):
//
//   1 Main      phase, air temp (big) + aim, humidity (big) + band,
//               % lost (big) + goal, batch hours, "!n" badge for warnings
//   2 Heat+fan  heater % (and its cap / BLOCK), fan % + rpm, AUTO / MAN
//   3 Weight    start, now, and the "done at" weight; by weight or timed
//   4 Alerts    the fault in words, then each warning
//
// Main is replaced by the TEST menu, a running test's progress, or a
// finished test's "plug in USB" message when one of those is going on.
//
// It jumps to Alerts when a fault or a new warning appears, and goes back to
// Main 30 s after the last press. It redraws once a second.
//
// Like every other part, it reports itself found / MISSING: unplugged, the box
// carries on without it, and it's set up again when it comes back.
//
// Library: U8g2 (draws into a 512-byte copy of the screen in RAM, then sends
// it all over I2C in one go with sendBuffer()).

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include <U8g2lib.h>
#include "batch.h"
#include "recipe.h"
#include "test_run.h"

// Everything the screens show, collected by main.cpp once per loop. Keeping it
// in one struct means the display never has to reach into the other parts.
struct DisplayData {
  Batch::Phase phase;              // the real phase (PAUSED / FAULT included)
  Batch::Phase dryingPhase;        // the phase underneath a PAUSED / FAULT
  Profile      profile;
  uint8_t      faultCode;
  bool         climateOk;
  float        tempC;
  float        rh;
  const PhaseTargets* targets;     // what the brain aims for (nullptr if not drying)
  float        lossPct;            // NAN = unknown
  float        integrityPts;       // +- points of % lost (NAN = not known yet)
  char         grade;              // 'G' good, 'F' fair, 'P' poor, '-' not yet
  bool         byWeight;           // false = this phase ends on time
  float        startG;             // NAN = not taken
  float        nowG;               // NAN = no reading
  float        batchHours;
  uint16_t     speed;              // batch clock speed-up (1 = real time)
  uint8_t      heaterPct;          // what the heater is really doing (0 if blocked)
  bool         heaterBlocked;
  uint8_t      heaterLimitPct;     // the most it may give right now (time limits: 100, 80 or 60)
  uint8_t      fanPct;
  uint16_t     fanRpm;
  const char*  mode;               // "AUTO", "MANUAL" or "TEST"
  uint16_t     warnings;           // WARN_ bit flags

  // The test menu and tuning tests (test_run.h).
  bool            menuActive;
  uint8_t         menuChoice;      // 0 heat, 1 quick, 2 tune, 3 check, 4 back
  TestRun::State  testState;
  const char*     testProgram;
  uint8_t         testStep;
  uint8_t         testSteps;
  const char*     testStepName;
  uint16_t        testMinLeft;
  float           testAimC;        // NAN in open-loop steps

  // The two-press start (main.cpp): 0 off, 1 empty?, 2 zeroing, 3 hang?, 4 weighing,
  // 5 zeroing / 6 weighing but not still after 5 min.
  uint8_t         startFlow;
  float           stillSpread;     // how far apart the last 3 x 20-s averages are (NAN = not yet)

  // The end-of-batch zero check (progress.h), shown in DONE.
  float           endZeroG;        // the empty rack (NAN = not checked yet)
  float           realLossPct;     // % lost with that taken into account (NAN = unknown)
};

class Display {
public:
  void begin(TwoWire& bus);              // call once in setup(), after Wire.begin()
  void update(const DisplayData& d);     // call every loop(); redraws once a second

  void nextScreen();                     // short button press
  void showMain();

private:
  enum class Screen : uint8_t { Main, HeatFan, Weight, Alerts };
  static constexpr uint8_t SCREEN_COUNT = 4;

  bool probe();          // is anything answering at the OLED's address?
  void init();           // send the OLED its start-up settings

  void drawMain(const DisplayData& d);
  void drawReady(const DisplayData& d);
  void drawHeatFan(const DisplayData& d);
  void drawWeight(const DisplayData& d);
  void drawAlerts(const DisplayData& d);
  void drawMenu(const DisplayData& d);
  void drawTest(const DisplayData& d);
  void drawTestDone(const DisplayData& d);
  void drawStartFlow(const DisplayData& d);
  void drawDone(const DisplayData& d);
  void drawPageDots();

  // Tiny "cursor" helpers: each screen is a list of lines, top to bottom.
  void text(const char* s);    // small line (5 x 7 font: 6 characters across)
  void big(const char* s);     // big line (7 x 14 bold: 4 characters across)
  void badge(const char* s);   // small text, inverted (white box, black letters)
  void rule();                 // a thin line across
  void gap(int px) { y_ += px; }

  // U8g2 object for this exact screen: SSD1306, 128x32, "F" = full buffer in
  // RAM, "HW_I2C" = the ESP32's I2C hardware (our Wire bus).
  U8G2_SSD1306_128X32_UNIVISION_F_HW_I2C u8g2_{ U8G2_R1, U8X8_PIN_NONE };

  TwoWire* bus_         = nullptr;
  bool     present_     = false;
  bool     seen_        = false;     // found at least once ("back online" vs "found")
  Screen   screen_      = Screen::Main;
  int      y_           = 0;         // where the next line goes
  uint32_t lastDrawMs_  = 0;
  uint32_t lastPressMs_ = 0;
  uint16_t prevWarnings_ = 0;
  uint8_t  prevFault_    = 0;
};
