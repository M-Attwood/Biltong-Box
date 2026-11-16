// fan.cpp - see fan.h for the behaviour.

#include "fan.h"
#include "config.h"
#include "soc/gpio_reg.h"   // GPIO_IN_REG / GPIO_IN1_REG: the chip's input registers
#include "soc/soc.h"        // REG_READ

namespace {
constexpr uint32_t PWM_FREQ_HZ      = 25000;  // 4-pin fan standard: 21-28 kHz (above hearing)
constexpr uint8_t  PWM_BITS         = 8;      // duty steps 0-255
constexpr uint32_t PWM_MAX          = (1u << PWM_BITS) - 1;
constexpr uint8_t  PULSES_PER_REV   = 2;      // PC fans pulse the tach twice per turn
constexpr uint32_t RPM_PERIOD_MS    = 1000;   // work out the RPM once a second

// Tach sampling: every 100 us (10,000 times a second). A new level must hold for
// 4 samples (0.4 ms) before we believe it. Noise spikes last microseconds; a real
// tach pulse lasts over 3 ms even at the PVA080G12Q's top speed (about 4,600 rpm).
constexpr uint32_t SAMPLE_PERIOD_US = 100;
constexpr uint8_t  STABLE_SAMPLES   = 4;

// Read a pin straight from the chip's input register. Interrupt code that runs
// this often should be as fast as possible and must only touch internal RAM and
// registers, so we skip digitalRead() here.
inline bool IRAM_ATTR readPinFast(int pin) {
  return pin < 32 ? ((REG_READ(GPIO_IN_REG) >> pin) & 1)
                  : ((REG_READ(GPIO_IN1_REG) >> (pin - 32)) & 1);
}
}  // namespace

Fan* Fan::instance_ = nullptr;

Fan::Fan(int pwmPin, int tachPin, uint8_t pwmChannel, uint8_t sampleTimer)
    : pwmPin_(pwmPin), tachPin_(tachPin), channel_(pwmChannel), timerNum_(sampleTimer) {}

void Fan::begin() {
  instance_ = this;

  // PWM: the ESP32's "LEDC" hardware makes the 25 kHz signal by itself,
  // so loop() never has to toggle the pin.
  ledcSetup(channel_, PWM_FREQ_HZ, PWM_BITS);
  ledcAttachPin(pwmPin_, channel_);

  // Tach: GPIO 35 is input-only with no internal pull-up - the external 4.7k does it.
  pinMode(tachPin_, INPUT);

  // Hardware timer: the 80 MHz clock divided by 80 = 1 MHz, so it counts microseconds.
  // Every SAMPLE_PERIOD_US it fires onSampleTimer(), then starts again (auto-reload).
  timer_ = timerBegin(timerNum_, 80, true);
  timerAttachInterrupt(timer_, &Fan::onSampleTimer, true);
  timerAlarmWrite(timer_, SAMPLE_PERIOD_US, true);
  timerAlarmEnable(timer_);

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

  // Snapshot the counters. Only the interrupt changes them, and reading one
  // 32-bit value is a single step on the ESP32, so we can't catch it half-written.
  const uint32_t pulses = pulses_;
  const uint32_t raw    = rawEdges_;
  const uint32_t dtMs   = now - lastRpmMs_;

  // pulses -> revolutions -> per minute (unsigned maths copes with wrap-around)
  rpm_    = static_cast<uint16_t>((pulses - lastPulses_) * 60000UL / (PULSES_PER_REV * dtMs));
  rawRpm_ = static_cast<uint16_t>((raw - lastRaw_) * 60000UL / (PULSES_PER_REV * dtMs));
  lastPulses_ = pulses;
  lastRaw_    = raw;
  lastRpmMs_  = now;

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

// Runs in "interrupt context", 10,000 times a second: it interrupts whatever
// loop() was doing, so it must be tiny and fast. No Serial, no delay.
void IRAM_ATTR Fan::onSampleTimer() {
  Fan* fan = instance_;
  if (fan == nullptr) return;

  const bool level = readPinFast(fan->tachPin_);

  // Raw count, for comparison: every HIGH -> LOW the sampler sees, noise and all.
  if (!level && fan->lastSample_) fan->rawEdges_ = fan->rawEdges_ + 1;
  fan->lastSample_ = level;

  // Debounce: ignore the new level until it has held for STABLE_SAMPLES samples.
  if (level == fan->cleanLevel_) {
    fan->stableCount_ = 0;     // agrees with what we believe: nothing to do
    return;
  }
  if (++fan->stableCount_ < STABLE_SAMPLES) return;   // not steady long enough yet

  fan->stableCount_ = 0;
  fan->cleanLevel_  = level;   // it held: accept the new level
  if (!level) fan->pulses_ = fan->pulses_ + 1;   // a clean HIGH -> LOW = one tach pulse
}
