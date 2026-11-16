// fan.cpp - see fan.h for the behaviour.

#include "fan.h"
#include "config.h"

namespace {
constexpr uint32_t PWM_FREQ_HZ     = 25000;  // 4-pin fan standard: 21-28 kHz (above hearing)
constexpr uint8_t  PWM_BITS        = 8;      // duty steps 0-255
constexpr uint32_t PWM_MAX         = (1u << PWM_BITS) - 1;
constexpr uint8_t  PULSES_PER_REV  = 2;      // PC fans pulse the tach twice per turn
constexpr uint32_t RPM_PERIOD_MS   = 1000;   // work out the RPM once a second
// Noise filter: ignore edges closer together than this. At the fan's top speed
// (3000 rpm) real pulses are 10 ms apart, so 2 ms only throws away spikes.
constexpr uint32_t MIN_EDGE_GAP_US = 2000;
}  // namespace

Fan::Fan(int pwmPin, int tachPin, uint8_t pwmChannel)
    : pwmPin_(pwmPin), tachPin_(tachPin), channel_(pwmChannel) {}

void Fan::begin() {
  // PWM: the ESP32's "LEDC" hardware makes the 25 kHz signal by itself,
  // so loop() never has to toggle the pin.
  ledcSetup(channel_, PWM_FREQ_HZ, PWM_BITS);
  ledcAttachPin(pwmPin_, channel_);

  // Tach: GPIO 35 is input-only with no internal pull-up - the external 10k does it.
  pinMode(tachPin_, INPUT);
  // Run onTachPulse() the instant the wire goes HIGH -> LOW (a "falling edge").
  attachInterruptArg(digitalPinToInterrupt(tachPin_), onTachPulse, this, FALLING);

  lastRpmMs_ = millis();
  speedUpMs_ = millis();
  setPercent(0);
}

void Fan::setPercent(uint8_t pct) {
  if (pct > 100) pct = 100;
  if (pct > percent_) speedUpMs_ = millis();   // give it time to get up to speed
  percent_ = pct;

  uint32_t duty = pct * PWM_MAX / 100;
  if (FAN_PWM_INVERTED) duty = PWM_MAX - duty;   // only if a transistor drives the blue wire
  ledcWrite(channel_, duty);
}

void Fan::update() {
  const uint32_t now = millis();
  if (now - lastRpmMs_ < RPM_PERIOD_MS) return;

  // Snapshot the counter. Only the interrupt ever changes it, and reading one
  // 32-bit value is a single step on the ESP32, so we can't catch it half-written.
  const uint32_t pulses = pulses_;
  const uint32_t count  = pulses - lastPulses_;   // unsigned maths copes with wrap-around
  const uint32_t dtMs   = now - lastRpmMs_;
  lastPulses_ = pulses;
  lastRpmMs_  = now;

  // pulses -> revolutions -> per minute
  rpm_ = static_cast<uint16_t>(count * 60000UL / (PULSES_PER_REV * dtMs));

  // ---- Stall check ----
  if (rpm_ >= FAN_STALL_RPM) {
    slow_ = false;
    if (status_ != Status::Ok) {
      Serial.printf("Fan: %s (%u rpm)\n", status_ == Status::Stalled ? "spinning again" : "spinning", rpm_);
      status_ = Status::Ok;
    }
    return;
  }

  // Too slow. Only judge it if we've asked for real speed AND it's had time to spin up.
  const bool shouldBeSpinning = percent_ >= FAN_STALL_CHECK_MIN_PCT &&
                                now - speedUpMs_ >= FAN_SPINUP_GRACE_MS;
  if (!shouldBeSpinning) {
    slow_ = false;
    return;
  }
  if (!slow_) {               // just went slow: start the clock
    slow_ = true;
    slowSinceMs_ = now;
  } else if (now - slowSinceMs_ >= FAN_STALL_TIME_MS && status_ != Status::Stalled) {
    Serial.printf("Fan: STALLED (%u rpm at %u %%)\n", rpm_, percent_);
    status_ = Status::Stalled;
  }
}

// Runs in "interrupt context": it interrupts whatever loop() was doing, so it
// must be tiny and fast. No Serial, no delay - just count.
void IRAM_ATTR Fan::onTachPulse(void* self) {
  Fan* fan = static_cast<Fan*>(self);

  // Noise check 1: is the wire STILL low? The fan's PWM wire runs right next to
  // the tach wire, and every PWM switch leaks a ~1 us spike onto it ("crosstalk").
  // By the time we get here (a few us later) a spike has already gone, but a
  // real tach pulse holds the wire low for milliseconds.
  if (digitalRead(fan->tachPin_) != LOW) return;

  // Noise check 2: too soon after the last real pulse to be another one.
  const uint32_t now = micros();
  if (now - fan->lastEdgeUs_ < MIN_EDGE_GAP_US) return;

  fan->lastEdgeUs_ = now;
  fan->pulses_ = fan->pulses_ + 1;   // written this way because ++ on a volatile is deprecated in C++20
}
