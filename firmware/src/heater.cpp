// heater.cpp - see heater.h for the behaviour.

#include "heater.h"
#include "config.h"
#include <esp_attr.h>     // RTC_NOINIT_ATTR
#include <esp_system.h>   // esp_reset_reason()

namespace {
// The time limits are also kept in the chip's RTC memory. RTC memory keeps its
// contents through a reboot (watchdog, crash, the RST button) but not through
// a power cut. So a reboot can't hand the heater a fresh budget while the pads
// are still hot - and after a power cut they've cooled down anyway.
// RTC_NOINIT_ATTR = "put this in RTC memory and DON'T clear it at start-up".
// The magic number tells real saved values from the random junk RTC memory
// holds after a power-up.
constexpr uint32_t BUDGET_MAGIC = 0xB1170A60;
RTC_NOINIT_ATTR uint32_t rtcMagic;
RTC_NOINIT_ATTR float    rtcTopUsedS;
RTC_NOINIT_ATTR float    rtcHighUsedS;
RTC_NOINIT_ATTR bool     rtcTopHeld;
RTC_NOINIT_ATTR bool     rtcHighHeld;

void saveToRtc(const HeatBudget& top, const HeatBudget& high) {
  rtcTopUsedS  = top.usedS();
  rtcTopHeld   = top.held();
  rtcHighUsedS = high.usedS();
  rtcHighHeld  = high.held();
  rtcMagic     = BUDGET_MAGIC;
}
}  // namespace

// ---------- HeatBudget ----------

void HeatBudget::tick(uint8_t appliedPct) {
  if (appliedPct > abovePct_) usedS_ += 1.0f;                          // above the line: use it up
  else                        usedS_ -= 1.0f / HEATER_RECOVER_SLOWER;  // at or below: recover, slower
  if (usedS_ < 0.0f) usedS_ = 0.0f;

  if (!held_ && usedS_ >= maxS_)      held_ = true;    // used up: hold the heat down
  else if (held_ && usedS_ <= 0.0f)   held_ = false;   // fully recovered: let it go
}

void HeatBudget::restore(float usedS, bool held) {
  // !(x >= 0) is also true for NAN ("not a number"), so junk can't get in.
  if (!(usedS >= 0.0f)) usedS = 0.0f;
  if (usedS > maxS_ * 2) usedS = maxS_ * 2;   // a little slack: the limit may have been shortened
  usedS_ = usedS;
  held_  = held && usedS_ > 0.0f;
}

// ---------- Heater ----------

Heater::Heater(int pin)
    : pin_(pin),
      top_(HEATER_HIGH_PCT, HEATER_TOP_MAX_S),
      high_(HEATER_SUSTAINED_PCT, HEATER_HIGH_MAX_S) {}

void Heater::begin() {
  digitalWrite(pin_, LOW);   // set the level BEFORE making it an output, so it never blips on
  pinMode(pin_, OUTPUT);
  on_ = false;
  windowStartMs_ = millis();
  budgetMs_      = millis();

  // A reboot (anything but a power-up): carry on with the time limits where they were.
  if (esp_reset_reason() != ESP_RST_POWERON && rtcMagic == BUDGET_MAGIC) {
    top_.restore(rtcTopUsedS, rtcTopHeld);
    high_.restore(rtcHighUsedS, rtcHighHeld);
  }
  saveToRtc(top_, high_);
}

void Heater::setPercent(uint8_t pct) {
  if (pct > HEATER_MAX_PCT) pct = HEATER_MAX_PCT;
  percent_ = pct;
}

uint8_t Heater::limitPct() const {
  uint8_t limit = HEATER_MAX_PCT;
  if (top_.held())  limit = min(limit, top_.abovePct());
  if (high_.held()) limit = min(limit, high_.abovePct());
  return limit;
}

void Heater::update(bool allowed) {
  allowed_ = allowed;
  const uint32_t now = millis();

  // Once a second, charge the time limits with the heat the pads really got.
  // "while", not "if": if loop() was held up for a few seconds, it catches up.
  while (now - budgetMs_ >= 1000) {
    budgetMs_ += 1000;
    tickBudgets();
  }

  // Start a new 2-second window when the old one has run out.
  if (now - windowStartMs_ >= HEATER_WINDOW_MS) windowStartMs_ = now;

  // How long to be ON in this window: e.g. 30 % of 2000 ms = 600 ms.
  // effectivePercent() = what was asked for, but never above the time limits.
  const uint32_t onMs = HEATER_WINDOW_MS * effectivePercent() / 100;

  // ON only if allowed AND we're still inside the ON part of the window.
  drive(allowed && (now - windowStartMs_) < onMs);
}

void Heater::tickBudgets() {
  const uint8_t before = limitPct();
  const uint8_t got    = appliedPercent();   // 0 while blocked: the pads are cooling
  top_.tick(got);
  high_.tick(got);
  saveToRtc(top_, high_);

  const uint8_t after = limitPct();
  if (after < before) {
    Serial.printf("Heater: high-heat time used up - held at %u %% while it recovers (protects the tub)\n", after);
  } else if (after > before) {
    Serial.printf("Heater: recovered - up to %u %% allowed again\n", after);
  }
}

void Heater::drive(bool on) {
  if (on == on_) return;            // no change: nothing to do
  digitalWrite(pin_, on ? HIGH : LOW);
  on_ = on;
}
