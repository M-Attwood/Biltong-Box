// climate_sensor.h - what ANY temperature/humidity sensor must be able to do.
//
// This is a "base class": it defines the shared interface and the shared
// health tracking. Each real sensor (DHT11, SHT31) is a "derived class" that
// only adds the part that's different: how to talk to its chip.
//
// The rest of the program only ever uses ClimateSensor, so swapping the
// DHT11 for an SHT31 later is a one-line change in main.cpp.

#pragma once
#include <Arduino.h>

class ClimateSensor {
public:
  enum class Status : uint8_t { Starting, Ok, Missing };

  virtual ~ClimateSensor() = default;

  // Every sensor MUST provide these ("= 0" means: no code here, derived class fills it in).
  virtual bool        update() = 0;      // call every loop(); true when a NEW good reading arrived
  virtual const char* name() const = 0;  // for log messages, e.g. "DHT11"

  // Shared by every sensor.
  Status status() const       { return status_; }
  bool   ok() const           { return status_ == Status::Ok; }
  float  temperatureC() const { return tempC_; }   // NAN when missing
  float  humidity() const     { return rh_; }      // NAN when missing

protected:
  // "protected" = usable by derived classes, hidden from everyone else.
  bool acceptReading(float tempC, float rh);   // sanity-checks, then stores; false if rejected
  void recordFailure(const char* why);

private:
  Status  status_   = Status::Starting;
  uint8_t failures_ = 0;   // failures in a row
  float   tempC_    = NAN;
  float   rh_       = NAN;
};
