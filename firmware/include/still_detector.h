// still_detector.h - is the scale reading STILL (not swinging, not creeping)?
//
// Readings go into 20-second blocks. Each finished block's average is kept,
// and the reading counts as still once the last 3 blocks (a minute) agree
// within SCALE_STILL_TOL_G. A swinging rack, a hand on it, or a mount that's
// still creeping all keep the blocks apart - so it simply waits them out.
//
// Header-only: it's small.

#pragma once
#include <Arduino.h>
#include "averager.h"
#include "config.h"

class StillDetector {
public:
  void reset() {
    block_.clear();
    count_   = 0;
    started_ = false;
  }

  // Feed it a reading (grams) - once a second is plenty.
  void add(float grams, uint32_t nowMs) {
    if (isnan(grams)) return;
    if (!started_) {
      started_      = true;
      blockStartMs_ = nowMs;
    }
    block_.add(grams);
    if (nowMs - blockStartMs_ < SCALE_STILL_BLOCK_MS) return;

    // A block is finished: push its average in at the front, oldest drops off the end.
    for (uint8_t i = SCALE_STILL_BLOCKS - 1; i > 0; i--) means_[i] = means_[i - 1];
    means_[0] = block_.mean();
    if (count_ < SCALE_STILL_BLOCKS) count_++;
    block_.clear();
    blockStartMs_ = nowMs;
  }

  // How far apart the recent blocks are (NAN until there are enough of them).
  uint8_t blocks() const { return count_; }   // how many 20 s blocks are in (still needs SCALE_STILL_BLOCKS)

  float spread() const {
    if (count_ < SCALE_STILL_BLOCKS) return NAN;
    float lo = means_[0], hi = means_[0];
    for (uint8_t i = 1; i < SCALE_STILL_BLOCKS; i++) {
      lo = min(lo, means_[i]);
      hi = max(hi, means_[i]);
    }
    return hi - lo;
  }

  bool  still() const { return !isnan(spread()) && spread() <= SCALE_STILL_TOL_G; }

  // The steady value: the average of the recent blocks.
  float value() const {
    float sum = 0.0f;
    for (uint8_t i = 0; i < SCALE_STILL_BLOCKS; i++) sum += means_[i];
    return sum / SCALE_STILL_BLOCKS;
  }

private:
  Averager block_;
  uint32_t blockStartMs_ = 0;
  bool     started_      = false;
  float    means_[SCALE_STILL_BLOCKS] = {};
  uint8_t  count_        = 0;
};
