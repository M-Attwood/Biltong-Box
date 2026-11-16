// sht41.cpp - see sht41.h for the behaviour.
// Datasheet: Sensirion SHT4x, section 4.4 (commands), 4.5 (conversion), 4.4 (CRC).

#include "sht41.h"
#include "sensirion_crc.h"

namespace {
constexpr uint8_t  CMD_MEASURE_HIGH_PRECISION = 0xFD;
constexpr uint32_t MEASURE_TIME_MS            = 10;   // datasheet max is 8.3 ms; 10 gives margin
}  // namespace

Sht41::Sht41(uint8_t address, uint32_t periodMs)
    : address_(address), periodMs_(periodMs) {}

void Sht41::begin(TwoWire& bus) {
  bus_ = &bus;
  lastStartMs_ = millis() - periodMs_;   // first reading starts immediately
}

bool Sht41::update() {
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

bool Sht41::sendMeasureCommand() {
  bus_->beginTransmission(address_);
  bus_->write(CMD_MEASURE_HIGH_PRECISION);   // 1 byte (the SHT31 needed 2)
  return bus_->endTransmission() == 0;       // 0 = the sensor acknowledged (ACK)
}

bool Sht41::readResult() {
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

  // Datasheet formulas. The humidity one can stray slightly past 0-100 %,
  // so the datasheet says to clip it to that range.
  const float tempC = -45.0f + 175.0f * rawT / 65535.0f;
  const float rh    = constrain(-6.0f + 125.0f * rawRH / 65535.0f, 0.0f, 100.0f);

  return acceptReading(tempC, rh);
}
