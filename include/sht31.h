// sht31.h - non-blocking driver for the Sensirion SHT31 temperature/humidity sensor.
//
// How a reading works (single-shot mode, no clock stretching):
//   1. send the "measure" command        (takes well under 1 ms)
//   2. wait at least 15.5 ms             (the sensor is busy measuring;
//                                         we DON'T sit and wait - loop() keeps running)
//   3. read 6 bytes: temp(2) CRC(1) humidity(2) CRC(1)
//   4. check both CRCs, convert to °C and %RH
//
// Health:
//   STARTING  - just powered up, no answer yet
//   OK        - last reading was good
//   MISSING   - 3 attempts in a row failed (unplugged, broken wire, bad data)
// It keeps trying every period, so a re-plugged sensor comes back on its own.

#pragma once
#include <Arduino.h>
#include <Wire.h>

class Sht31 {
public:
  enum class Status : uint8_t { Starting, Ok, Missing };

  explicit Sht31(uint8_t address = 0x44, uint32_t periodMs = 2000);

  void begin(TwoWire& bus);   // call once in setup(), after the bus is started
  bool update();              // call every loop(); returns true when a NEW good reading arrived

  Status status() const       { return status_; }
  bool   ok() const           { return status_ == Status::Ok; }
  float  temperatureC() const { return tempC_; }   // last good value
  float  humidity() const     { return rh_; }      // last good value, %RH

private:
  enum class Step : uint8_t { Idle, Measuring };

  bool sendMeasureCommand();
  bool readResult();          // reads, checks CRC + range, stores the values
  void recordSuccess();
  void recordFailure(const char* why);
  static uint8_t crc8(const uint8_t* data, size_t len);

  TwoWire*       bus_ = nullptr;
  const uint8_t  address_;
  const uint32_t periodMs_;

  Step     step_        = Step::Idle;
  uint32_t lastStartMs_ = 0;   // when the last measurement was started
  uint8_t  failures_    = 0;   // failures in a row
  Status   status_      = Status::Starting;

  float tempC_ = NAN;          // NAN = "not a number": no reading yet
  float rh_    = NAN;
};
