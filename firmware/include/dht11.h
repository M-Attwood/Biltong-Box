// dht11.h - driver for the DHT11 temperature/humidity sensor (the blue kit module).
//
// The DHT11 uses its own one-wire protocol on a single data pin:
//
//   board:   pulls LOW for 20 ms ("wake up and measure")   <- done without blocking
//   board:   lets go of the line (pull-up brings it HIGH)
//   sensor:  LOW 80 us, HIGH 80 us                         ("I'm here")
//   sensor:  40 bits. Each bit = LOW 50 us, then HIGH for
//              ~27 us  -> a 0
//              ~70 us  -> a 1
//
//   40 bits = 5 bytes: humidity(int, decimal), temp(int, decimal), checksum
//
// The 20 ms wake-up is non-blocking. The 40 bits (about 4-5 ms) must be timed
// in microseconds, so that part runs with interrupts paused. That's a short,
// bounded wait once every 2 s, and acceptable.
//
// Accuracy is about ±2 °C and ±5 %RH: fine for learning, NOT good enough
// for the final box. Swap in the SHT31 later.

#pragma once
#include <Arduino.h>
#include "climate_sensor.h"

class Dht11 : public ClimateSensor {
public:
  explicit Dht11(uint8_t pin, uint32_t periodMs = 2000);   // DHT11 needs >= 1 s between reads

  void begin();
  bool update() override;
  const char* name() const override { return "DHT11"; }

private:
  enum class Step : uint8_t { Idle, WakePulse };

  bool    readFrame(uint8_t (&data)[5], const char*& why);
  int32_t levelTime(int level, uint32_t timeoutUs) const;   // us the pin stayed at level, -1 = timeout

  const uint8_t  pin_;
  const uint32_t periodMs_;

  Step     step_        = Step::Idle;
  uint32_t lastStartMs_ = 0;
};
