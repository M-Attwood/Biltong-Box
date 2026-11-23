// fan.h - a 4-pin PC fan: speed control, speed measurement and stall detection.
//
// Speed control (PWM): fan pin 4 (blue) <- GPIO. We send a 25 kHz on/off signal;
//   the % of each cycle it is "on" (the duty) is the speed we ask for.
// Speed measurement (tach): fan pin 3 (yellow) -> GPIO, with a 4.7k pull-up to
//   3.3 V and a 100 nF capacitor to GND. The fan pulls this wire to GND twice per
//   revolution.
//   The fan's own motor driver puts electrical noise on this wire, so we don't
//   trust single edges. A hardware timer samples the pin 10,000 times a second
//   and a new level only counts once it has held for several samples in a row:
//   the same idea as the button debounce, just much faster.
// Stall: if we've asked for real speed but the RPM stays near zero, the fan is
//   blocked or broken -> status STALLED (the heater must never run then).

#pragma once
#include <Arduino.h>

class Fan {
public:
  enum class Status : uint8_t { Starting, Ok, Stalled };

  Fan(int pwmPin, int tachPin, uint8_t pwmChannel, uint8_t sampleTimer);

  void begin();                     // call once in setup()
  void update();                    // call every loop(); works out RPM once a second
  void setPercent(uint8_t pct);     // 0-100 %

  uint8_t  percent() const { return percent_; }
  uint16_t rpm() const     { return rpm_; }      // from the debounced (clean) pulses
  uint16_t rawRpm() const  { return rawRpm_; }   // every edge the sampler saw - for debugging
  Status   status() const  { return status_; }
  bool     stalled() const { return status_ == Status::Stalled; }

private:
  // Runs 10,000 times a second from a hardware timer. "static" because the
  // timer calls a plain function; it reaches this Fan through instance_.
  // IRAM_ATTR keeps it in fast internal RAM, which interrupt code must use.
  static void IRAM_ATTR onSampleTimer();
  static Fan* instance_;

  const int     pwmPin_;
  const int     tachPin_;
  const uint8_t channel_;
  const uint8_t timerNum_;
  hw_timer_t*   timer_ = nullptr;

  uint8_t  percent_ = 0;
  uint16_t rpm_     = 0;
  uint16_t rawRpm_  = 0;
  Status   status_  = Status::Starting;

  // Shared between the timer interrupt and update(). "volatile" = it can change
  // at any moment, so the compiler must re-read it from memory every time.
  volatile uint32_t pulses_   = 0;   // clean HIGH->LOW changes (real tach pulses)
  volatile uint32_t rawEdges_ = 0;   // every HIGH->LOW sample change, noise included

  // Used only inside the interrupt.
  bool    lastSample_  = true;       // the previous raw sample
  bool    cleanLevel_  = true;       // the debounced level (the wire idles HIGH)
  uint8_t stableCount_ = 0;          // samples in a row that disagree with cleanLevel_

  uint32_t lastPulses_  = 0;   // pulse count at the last RPM calculation
  uint32_t lastRaw_     = 0;
  uint32_t lastRpmMs_   = 0;
  uint32_t speedUpMs_   = 0;   // when we last asked for more speed (spin-up grace)
  uint32_t slowSinceMs_ = 0;   // when the RPM first dropped too low
  bool     slow_        = false;
};
