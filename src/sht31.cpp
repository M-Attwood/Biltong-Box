// sht31.cpp - see sht31.h for the behaviour.
// Datasheet: Sensirion SHT3x-DIS, sections 4.3 (single shot), 4.12 (CRC), 4.13 (conversion).

#include "sht31.h"

namespace {
constexpr uint16_t CMD_MEASURE_HIGH_REP = 0x2400;  // single shot, high repeatability, no clock stretching
constexpr uint32_t MEASURE_TIME_MS      = 20;      // datasheet max is 15.5 ms; 20 gives margin
constexpr uint8_t  FAILURES_TO_MISSING  = 3;
}  // namespace

Sht31::Sht31(uint8_t address, uint32_t periodMs)
    : address_(address), periodMs_(periodMs) {}

void Sht31::begin(TwoWire& bus) {
  bus_ = &bus;
  // Pretend the last reading was one period ago, so the first one starts immediately.
  lastStartMs_ = millis() - periodMs_;
}

bool Sht31::update() {
  if (bus_ == nullptr) return false;   // begin() was never called
  const uint32_t now = millis();

  switch (step_) {
    case Step::Idle:
      if (now - lastStartMs_ < periodMs_) return false;   // not time yet
      lastStartMs_ = now;
      if (sendMeasureCommand()) step_ = Step::Measuring;
      else                      recordFailure("no answer");
      return false;

    case Step::Measuring:
      if (now - lastStartMs_ < MEASURE_TIME_MS) return false;  // still measuring
      step_ = Step::Idle;
      if (readResult()) {
        recordSuccess();
        return true;
      }
      return false;   // readResult() already recorded why it failed
  }
  return false;
}

// ---------- I2C ----------

bool Sht31::sendMeasureCommand() {
  bus_->beginTransmission(address_);
  bus_->write(static_cast<uint8_t>(CMD_MEASURE_HIGH_REP >> 8));    // high byte
  bus_->write(static_cast<uint8_t>(CMD_MEASURE_HIGH_REP & 0xFF));  // low byte
  return bus_->endTransmission() == 0;   // 0 = the sensor acknowledged (ACK)
}

bool Sht31::readResult() {
  uint8_t buf[6];
  if (bus_->requestFrom(address_, static_cast<uint8_t>(6)) != 6) {
    recordFailure("short read");
    return false;
  }
  for (uint8_t& b : buf) b = bus_->read();

  // Each 2-byte value is followed by its own CRC byte.
  if (crc8(&buf[0], 2) != buf[2] || crc8(&buf[3], 2) != buf[5]) {
    recordFailure("CRC mismatch");
    return false;
  }

  const uint16_t rawT  = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
  const uint16_t rawRH = (static_cast<uint16_t>(buf[3]) << 8) | buf[4];

  // Datasheet conversion formulas.
  const float t  = -45.0f + 175.0f * rawT  / 65535.0f;
  const float rh = 100.0f * rawRH / 65535.0f;

  // Plausibility: a box in an Australian garage won't be below -20 or above 85 °C.
  // Anything outside that is a wiring / sensor problem, not real data.
  if (t < -20.0f || t > 85.0f) {
    recordFailure("temperature out of range");
    return false;
  }

  tempC_ = t;
  rh_    = rh;
  return true;
}

// ---------- Health tracking ----------

void Sht31::recordSuccess() {
  failures_ = 0;
  if (status_ != Status::Ok) {
    Serial.println(status_ == Status::Missing ? "SHT31: back online" : "SHT31: found");
    status_ = Status::Ok;
  }
}

void Sht31::recordFailure(const char* why) {
  if (failures_ < 255) failures_++;
  if (failures_ >= FAILURES_TO_MISSING && status_ != Status::Missing) {
    Serial.printf("SHT31: MISSING (%s)\n", why);
    status_ = Status::Missing;
    tempC_  = NAN;   // don't let anyone use an old value as if it were current
    rh_     = NAN;
  }
}

// CRC-8 from the datasheet: polynomial 0x31 (x^8 + x^5 + x^4 + 1), start value 0xFF.
uint8_t Sht31::crc8(const uint8_t* data, size_t len) {
  uint8_t crc = 0xFF;
  for (size_t i = 0; i < len; i++) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; bit++) {
      crc = (crc & 0x80) ? static_cast<uint8_t>((crc << 1) ^ 0x31)
                         : static_cast<uint8_t>(crc << 1);
    }
  }
  return crc;
}
