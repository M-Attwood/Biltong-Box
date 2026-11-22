// scale.cpp - see scale.h for the behaviour.
// Reading method checked against Core Electronics' own HX710C driver
// (Makerverse_hx710c.py): wait for DOUT low, 24 data bits MSB first, 25 pulses
// in total for 10 Hz, 24-bit two's complement.

#include "scale.h"
#include "config.h"

namespace {
constexpr int32_t RAW_MAX = 0x7FFFFF;    // the largest 24-bit signed number (+8,388,607)
constexpr int32_t RAW_MIN = -0x800000;   // the smallest (-8,388,608)
constexpr uint8_t FAILURES_TO_MISSING = 3;

// A new reading only comes every 100 ms, so don't look for one sooner than this
// after the last. It also stops a DOUT wire stuck LOW (which looks "ready" all
// the time) from making us clock the chip on every single pass of loop().
constexpr uint32_t MIN_READ_GAP_MS = 50;

// While we clock out the 24 bits, nothing may interrupt us for long: if the
// clock pin stays HIGH for more than about 60 us the chip thinks we want it to
// power down. A "critical section" pauses interrupts for the ~50 us it takes.
portMUX_TYPE scaleMux = portMUX_INITIALIZER_UNLOCKED;
}  // namespace

Scale::Scale(int sckPin, int doutPin) : sck_(sckPin), dout_(doutPin) {}

void Scale::begin() {
  digitalWrite(sck_, LOW);          // SCK must idle LOW, or the chip powers down
  pinMode(sck_, OUTPUT);
  pinMode(dout_, INPUT);            // GPIO 34: input-only, no internal pull-up. The chip drives it;
                                    // the external 10k (R9) pulls it HIGH if the wire comes off

  prefs_.begin("biltongscale", /*readOnly=*/false);
  // isKey() first: asking for a value that was never saved makes the ESP32
  // core print a scary-looking (but harmless) red "NOT_FOUND" error.
  zero_          = prefs_.isKey("zero") ? prefs_.getInt("zero", 0) : 0;
  gramsPerCount_ = prefs_.isKey("cal")  ? prefs_.getFloat("cal", 0.0f) : 0.0f;

  lastReadingMs_ = millis();
}

bool Scale::update() {
  const uint32_t now = millis();

  // Too soon after the last reading for a new one to exist: don't even look.
  if (now - lastReadingMs_ < MIN_READ_GAP_MS) return false;

  // DOUT HIGH = "not ready yet". Readings should come every 100 ms; if none
  // arrives for SCALE_TIMEOUT_MS, count it as a failure.
  if (digitalRead(dout_) == HIGH) {
    if (now - lastReadingMs_ >= SCALE_TIMEOUT_MS) {
      lastReadingMs_ = now;
      recordFailure("no data");
    }
    return false;
  }

  const int32_t raw = readRaw();
  lastReadingMs_ = now;

  // After the 25th pulse a healthy chip lets DOUT go HIGH ("busy") until the
  // next reading is ready, about 100 ms later. Still LOW means DOUT is shorted
  // to GND or the chip is dead: the 24 "bits" we just read were all zeros, not
  // a real reading.
  if (digitalRead(dout_) == LOW) {
    recordFailure("DOUT stuck LOW - check the amplifier wiring");
    return false;
  }

  // A reading stuck at the very top or bottom means the load cell is unplugged
  // (or massively overloaded) - the amplifier's input has nothing sensible on it.
  if (raw >= RAW_MAX || raw <= RAW_MIN) {
    recordFailure("reading at its limit - load cell unplugged?");
    return false;
  }

  // Add to the 1-second average: a "ring buffer" of the last 10 readings.
  samples_[next_] = raw;
  next_ = (next_ + 1) % AVG_N;
  if (count_ < AVG_N) count_++;

  failures_ = 0;
  if (status_ != Status::Ok) {
    Serial.printf("Scale: %s\n", status_ == Status::Missing ? "back online" : "found");
    status_ = Status::Ok;
  }
  return true;
}

int32_t Scale::readRaw() {
  uint32_t value = 0;

  portENTER_CRITICAL(&scaleMux);
  for (uint8_t i = 0; i < 24; i++) {
    digitalWrite(sck_, HIGH);              // clock pulse: the chip puts the next bit on DOUT
    delayMicroseconds(1);
    value = (value << 1) | digitalRead(dout_);   // shift in the bit, MSB first
    digitalWrite(sck_, LOW);
    delayMicroseconds(1);
  }
  // 25th pulse: "next conversion: normal input, 10 readings a second".
  digitalWrite(sck_, HIGH);
  delayMicroseconds(1);
  digitalWrite(sck_, LOW);
  portEXIT_CRITICAL(&scaleMux);

  // Two's complement: if the top bit (bit 23) is 1 the number is negative.
  // Copy that 1 into the 8 spare bits above it so the 32-bit int reads correctly.
  if (value & 0x800000) value |= 0xFF000000;
  return static_cast<int32_t>(value);
}

int32_t Scale::rawAverage() const {
  if (count_ == 0) return 0;
  int64_t sum = 0;                         // 64-bit: 10 readings of up to 8 million won't overflow
  for (uint8_t i = 0; i < count_; i++) sum += samples_[i];
  return static_cast<int32_t>(sum / count_);
}

float Scale::grams() const {
  if (status_ != Status::Ok || !calibrated() || !averageReady()) return NAN;
  return (rawAverage() - zero_) * gramsPerCount_;
}

bool Scale::tare() {
  if (status_ != Status::Ok || !averageReady()) return false;   // need a full second of good data
  zero_ = rawAverage();
  prefs_.putInt("zero", zero_);
  return true;
}

bool Scale::calibrate(float knownGrams) {
  if (status_ != Status::Ok || !averageReady()) return false;
  const int32_t change = rawAverage() - zero_;
  // The known mass must move the reading clearly. Too small = nothing on the
  // rack, or the tare wasn't done with the rack empty.
  if (abs(change) < SCALE_MIN_CAL_COUNTS) return false;
  // Negative is fine: a HANGING load can pull the reading down. The sign of
  // g/count then flips too, and the grams still come out positive.
  gramsPerCount_ = knownGrams / change;
  prefs_.putFloat("cal", gramsPerCount_);
  return true;
}

// Move the zero so that a load reading `grams` right now reads 0 from now on.
// The start flow uses it with a carefully averaged "still" reading of the empty
// rack - better than tare(), which only takes the last second. Since
// grams = (raw - zero) x g/count, shifting zero by grams / (g/count) counts does it.
bool Scale::shiftZero(float grams) {
  if (!calibrated() || isnan(grams)) return false;
  zero_ += static_cast<int32_t>(lroundf(grams / gramsPerCount_));
  prefs_.putInt("zero", zero_);
  return true;
}

void Scale::recordFailure(const char* why) {
  if (failures_ < 255) failures_++;
  if (failures_ >= FAILURES_TO_MISSING && status_ != Status::Missing) {
    Serial.printf("Scale: MISSING (%s) - drying carries on without weight\n", why);
    status_ = Status::Missing;
    count_ = 0;   // throw away the old average: never let it pass for a current one
    next_  = 0;
  }
}
