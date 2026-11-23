// sht31.cpp - see sht31.h for the behaviour.
// Datasheet: Sensirion SHT3x-DIS, sections 4.3 (single shot), 4.12 (CRC), 4.13 (conversion).

#include "sht31.h"
#include "sensirion_crc.h"

namespace {
constexpr uint16_t CMD_MEASURE_HIGH_REP = 0x2400;  // single shot, high repeatability, no clock stretching
constexpr uint32_t MEASURE_TIME_MS      = 20;      // datasheet max is 15.5 ms; 20 gives margin
}  // namespace

Sht31::Sht31(uint8_t address, uint32_t periodMs)
    : address_(address), periodMs_(periodMs) {}

void Sht31::begin(TwoWire& bus) {
  bus_ = &bus;
  lastStartMs_ = millis() - periodMs_;   // first reading starts immediately
}

bool Sht31::update() {
  if (bus_ == nullptr) return false;   // begin() was never called
  const uint32_t now = millis();

  switch (step_) {
    case Step::Idle:
      if (now - lastStartMs_ < periodMs_) return false;
      lastStartMs_ = now;
      if (sendMeasureCommand()) step_ = Step::Measuring;
      else                      recordFailure("no answer");
      return false;

    case Step::Measuring:
      if (now - lastStartMs_ < MEASURE_TIME_MS) return false;
      step_ = Step::Idle;
      return readResult();
  }
  return false;
}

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

  if (sensirionCrc8(&buf[0], 2) != buf[2] || sensirionCrc8(&buf[3], 2) != buf[5]) {
    recordFailure("CRC mismatch");
    return false;
  }

  const uint16_t rawT  = (static_cast<uint16_t>(buf[0]) << 8) | buf[1];
  const uint16_t rawRH = (static_cast<uint16_t>(buf[3]) << 8) | buf[4];

  return acceptReading(-45.0f + 175.0f * rawT / 65535.0f,   // datasheet formulas
                       100.0f * rawRH / 65535.0f);
}
