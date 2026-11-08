// sht31.h - non-blocking driver for the Sensirion SHT31 temperature/humidity sensor.
// Not used yet (we're on the DHT11 for now) - ready for when an SHT31 is bought.
//
// How a reading works (single-shot mode, no clock stretching):
//   1. send the "measure" command        (takes well under 1 ms)
//   2. wait at least 15.5 ms             (we DON'T sit and wait - loop() keeps running)
//   3. read 6 bytes: temp(2) CRC(1) humidity(2) CRC(1)
//   4. check both CRCs, convert to °C and %RH
// Health tracking (STARTING / OK / MISSING) is shared, in ClimateSensor.

#pragma once
#include <Arduino.h>
#include <Wire.h>
#include "climate_sensor.h"

class Sht31 : public ClimateSensor {
public:
  explicit Sht31(uint8_t address = 0x44, uint32_t periodMs = 2000);

  void begin(TwoWire& bus);   // call once in setup(), after Wire.begin()
  bool update() override;
  const char* name() const override { return "SHT31"; }

private:
  enum class Step : uint8_t { Idle, Measuring };

  bool sendMeasureCommand();
  bool readResult();
  static uint8_t crc8(const uint8_t* data, size_t len);

  TwoWire*       bus_ = nullptr;
  const uint8_t  address_;
  const uint32_t periodMs_;

  Step     step_        = Step::Idle;
  uint32_t lastStartMs_ = 0;
};
