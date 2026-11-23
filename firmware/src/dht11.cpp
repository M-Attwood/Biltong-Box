// dht11.cpp - see dht11.h for the protocol.

#include "dht11.h"

namespace {
constexpr uint32_t WAKE_LOW_MS      = 20;   // datasheet: at least 18 ms
constexpr int32_t  ONE_THRESHOLD_US = 40;   // HIGH longer than this = a 1 bit (0 ≈ 27 us, 1 ≈ 70 us)

// A "spinlock" that pauses interrupts on this core while we time the bits.
portMUX_TYPE dhtMux = portMUX_INITIALIZER_UNLOCKED;
}  // namespace

Dht11::Dht11(uint8_t pin, uint32_t periodMs)
    : pin_(pin), periodMs_(periodMs) {}

void Dht11::begin() {
  pinMode(pin_, INPUT_PULLUP);           // idle: line released, pulled HIGH
  lastStartMs_ = millis() - periodMs_;   // first reading starts immediately
}

bool Dht11::update() {
  const uint32_t now = millis();

  switch (step_) {
    case Step::Idle:
      if (now - lastStartMs_ < periodMs_) return false;
      lastStartMs_ = now;
      // Wake-up signal: drive the line LOW, then come back later (no waiting here).
      pinMode(pin_, OUTPUT);
      digitalWrite(pin_, LOW);
      step_ = Step::WakePulse;
      return false;

    case Step::WakePulse: {
      if (now - lastStartMs_ < WAKE_LOW_MS) return false;
      step_ = Step::Idle;

      uint8_t     data[5];
      const char* why = "unknown";
      if (!readFrame(data, why)) {
        recordFailure(why);
        return false;
      }

      // Checksum: the 5th byte is the low 8 bits of the sum of the first 4.
      if (((data[0] + data[1] + data[2] + data[3]) & 0xFF) != data[4]) {
        recordFailure("checksum mismatch");
        return false;
      }

      const float rh = data[0] + data[1] * 0.1f;
      float t = data[2] + (data[3] & 0x7F) * 0.1f;
      if (data[3] & 0x80) t = -t;   // top bit of the temp decimal = below zero

      return acceptReading(t, rh);
    }
  }
  return false;
}

// Release the line and time the sensor's reply. Runs with interrupts paused (~5 ms).
bool Dht11::readFrame(uint8_t (&data)[5], const char*& why) {
  for (uint8_t& b : data) b = 0;
  bool ok = true;

  pinMode(pin_, INPUT_PULLUP);   // let go: the pull-up takes the line HIGH, the sensor takes over

  portENTER_CRITICAL(&dhtMux);

  // Sensor response: it pulls LOW within ~40 us, holds LOW ~80 us, then HIGH ~80 us.
  if (levelTime(HIGH, 100) < 0) {
    why = "no response";
    ok = false;
  } else if (levelTime(LOW, 120) < 0 || levelTime(HIGH, 120) < 0) {
    why = "bad response";
    ok = false;
  } else {
    // 40 data bits, most significant bit first.
    for (uint8_t i = 0; i < 40; i++) {
      if (levelTime(LOW, 100) < 0) { why = "bit timeout"; ok = false; break; }
      const int32_t highUs = levelTime(HIGH, 120);
      if (highUs < 0)              { why = "bit timeout"; ok = false; break; }

      data[i / 8] <<= 1;                                // make room for the next bit
      if (highUs > ONE_THRESHOLD_US) data[i / 8] |= 1;  // long HIGH = 1
    }
  }

  portEXIT_CRITICAL(&dhtMux);
  return ok;   // (no Serial printing in here - interrupts were paused)
}

int32_t Dht11::levelTime(int level, uint32_t timeoutUs) const {
  const uint32_t start = micros();
  while (digitalRead(pin_) == level) {
    if (micros() - start > timeoutUs) return -1;
  }
  return static_cast<int32_t>(micros() - start);
}
