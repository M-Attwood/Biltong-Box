// sht41.h - non-blocking driver for the Sensirion SHT41 temperature/humidity sensor
// (Adafruit breakout ADA5776, I2C address 0x44).
//
// How a reading works (high-precision single shot):
//   1. send the 1-byte "measure" command 0xFD
//   2. wait at least 8.3 ms             (we DON'T sit and wait - loop() keeps running)
//   3. read 6 bytes: temp(2) CRC(1) humidity(2) CRC(1)
//   4. check both CRCs, convert to °C and %RH
// It's the SHT31's younger sibling: same steps, same CRC, a shorter command,
// a faster measurement and a slightly different humidity formula.
// Health tracking (STARTING / OK / MISSING) is shared, in ClimateSensor.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "climate_sensor.h"

class Sht41 : public ClimateSensor {
public:
  explicit Sht41(uint8_t address = 0x44, uint32_t periodMs = 2000);

  void begin(TwoWire& bus);   // call once in setup(), after Wire.begin()
  bool update() override;
  const char* name() const override { return "SHT41"; }

private:
  enum class Step : uint8_t { Idle, Measuring };

  bool sendMeasureCommand();
  bool readResult();

  TwoWire*       bus_ = nullptr;
  const uint8_t  address_;
  const uint32_t periodMs_;

  Step     step_        = Step::Idle;
  uint32_t lastStartMs_ = 0;
};
