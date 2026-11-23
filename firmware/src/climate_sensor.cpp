// climate_sensor.cpp - health tracking shared by every climate sensor.

#include "climate_sensor.h"

namespace {
constexpr uint8_t FAILURES_TO_MISSING = 3;
}  // namespace

bool ClimateSensor::acceptReading(float tempC, float rh) {
  // Plausibility: a box in an Australian garage won't be below -20 or above 85 °C,
  // and humidity can't be 0 % or over 100 %. Anything else is a sensor/wiring fault.
  if (tempC < -20.0f || tempC > 85.0f) { recordFailure("temperature out of range"); return false; }
  if (rh <= 0.0f || rh > 100.0f)       { recordFailure("humidity out of range");    return false; }

  tempC_    = tempC;
  rh_       = rh;
  failures_ = 0;

  if (status_ != Status::Ok) {
    Serial.printf("%s: %s\n", name(), status_ == Status::Missing ? "back online" : "found");
    status_ = Status::Ok;
  }
  return true;
}

void ClimateSensor::recordFailure(const char* why) {
  if (failures_ < 255) failures_++;
  if (failures_ >= FAILURES_TO_MISSING && status_ != Status::Missing) {
    Serial.printf("%s: MISSING (%s)\n", name(), why);
    status_ = Status::Missing;
    tempC_  = NAN;   // never let an old value pass for a current one
    rh_     = NAN;
  }
}
