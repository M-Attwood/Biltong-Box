// scale.h - the load cell + Makerverse amplifier (HX710C chip): weight in grams.
//
// How the amplifier talks (a 2-wire "clock and data" link, like the HX711):
//   1. When a new reading is ready (10 times a second) it pulls DOUT LOW.
//   2. We send 24 clock pulses on SCK; after each one we read one bit on DOUT,
//      most significant bit first. Together they make a 24-bit number.
//   3. One more pulse (the 25th) tells it "same again next time: 10 per second".
//   4. The number is SIGNED (it can be negative), stored as "two's complement".
//
// Turning that number into grams takes two saved values:
//   zero      = the reading with the EMPTY rack       (set with tare())
//   g/count   = grams per step of the reading         (set with calibrate())
//   grams     = (reading - zero) x g/count
// Both are saved to flash, so a power cut doesn't lose them.
//
// Readings are averaged over the last 10 (one second) to smooth out noise.
// Health: STARTING / OK / MISSING, like the climate sensor. MISSING covers a
// silent chip, a reading stuck at its limit (load cell unplugged), and a DOUT
// wire stuck LOW or unplugged. A missing scale is NOT a fault: the box keeps
// drying on temperature and humidity alone.

#pragma once
#include <Arduino.h>
#include <Preferences.h>

class Scale {
public:
  enum class Status : uint8_t { Starting, Ok, Missing };

  Scale(int sckPin, int doutPin);

  void begin();      // set up the pins, load zero + calibration from flash
  bool update();     // call every loop(); true when a NEW reading arrived

  Status  status() const     { return status_; }
  bool    calibrated() const { return gramsPerCount_ != 0.0f; }
  bool    averageReady() const { return count_ == AVG_N; }
  int32_t rawAverage() const;                // averaged reading, in counts
  float   grams() const;                     // averaged, zeroed, calibrated. NAN if not available

  int32_t zero() const          { return zero_; }            // for the Under the hood page
  float   gramsPerCount() const { return gramsPerCount_; }

  bool tare();                               // "this is zero" - the rack is EMPTY
  bool calibrate(float knownGrams);          // "this is knownGrams" - a known mass is on the rack
  bool shiftZero(float grams);               // "what reads `grams` now is zero from now on" (saved)

private:
  static constexpr uint8_t AVG_N = 10;       // average over 10 readings = 1 second

  int32_t readRaw();                         // clock out one reading (about 50 us)
  void    recordFailure(const char* why);

  const int sck_;
  const int dout_;

  int32_t samples_[AVG_N] = {};
  uint8_t count_ = 0;                        // how many samples are in the buffer (up to AVG_N)
  uint8_t next_  = 0;                        // where the next one goes (it wraps round)

  int32_t zero_          = 0;
  float   gramsPerCount_ = 0.0f;             // 0 = not calibrated yet

  Status   status_        = Status::Starting;
  uint8_t  failures_      = 0;
  uint32_t lastReadingMs_ = 0;

  Preferences prefs_;
};
