// fan.h - a 4-pin PC fan: speed control, speed measurement and stall detection.
//
// Speed control (PWM): fan pin 4 (blue) <- GPIO. We send a 25 kHz on/off signal;
//   the % of each cycle it is "on" (the duty) is the speed we ask for.
// Speed measurement (tach): fan pin 3 (yellow) -> GPIO, with a 10k pull-up to 3.3 V.
//   The fan pulls this wire to GND twice per revolution. An interrupt counts
//   those pulses; once a second we turn the count into RPM.
// Stall: if we've asked for real speed but the RPM stays near zero, the fan is
//   blocked or broken -> status STALLED (the heater must never run then).

#pragma once
#include <Arduino.h>

class Fan {
public:
  enum class Status : uint8_t { Starting, Ok, Stalled };

  Fan(int pwmPin, int tachPin, uint8_t pwmChannel);

  void begin();                     // call once in setup()
  void update();                    // call every loop(); works out RPM once a second
  void setPercent(uint8_t pct);     // 0-100 %

  uint8_t  percent() const { return percent_; }
  uint16_t rpm() const     { return rpm_; }
  Status   status() const  { return status_; }
  bool     stalled() const { return status_ == Status::Stalled; }

private:
  // The interrupt handler. "static" because the hardware calls a plain function;
  // we pass it a pointer to this Fan so it knows whose counter to bump.
  // IRAM_ATTR keeps it in fast internal RAM, which interrupt code must use.
  static void IRAM_ATTR onTachPulse(void* self);

  const int     pwmPin_;
  const int     tachPin_;
  const uint8_t channel_;

  uint8_t  percent_ = 0;
  uint16_t rpm_     = 0;
  Status   status_  = Status::Starting;

  // Shared with the interrupt. "volatile" = it can change at any moment,
  // so the compiler must re-read it from memory every time.
  volatile uint32_t pulses_     = 0;
  volatile uint32_t lastEdgeUs_ = 0;

  uint32_t lastPulses_  = 0;   // pulse count at the last RPM calculation
  uint32_t lastRpmMs_   = 0;
  uint32_t speedUpMs_   = 0;   // when we last asked for more speed (spin-up grace)
  uint32_t slowSinceMs_ = 0;   // when the RPM first dropped too low
  bool     slow_        = false;
};
