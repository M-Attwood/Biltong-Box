// ota.h - firmware updates over the internet (v1.2.0). "OTA" = over the air.
//
// The box downloads a new firmware from this project's GitHub releases and
// installs it itself, so it can be updated from anywhere:
//   1. A release is published on GitHub, e.g. v1.2.1, with firmware.bin
//      attached (the GitHub Action does it when a v... tag is pushed).
//   2. The Under the hood page sees it's newer and asks the box to install it:
//      POST /api/ota with tag=v1.2.1 (from home or through the cloud, with the PIN).
//   3. A task on core 0 downloads it straight into the OTHER firmware slot.
//      The flash holds two (app0 and app1): one runs, the other takes the new
//      one, so the running firmware is never touched. The heater is held off
//      meanwhile; nothing else changes.
//   4. Update.end() checks the whole image (its SHA-256 fingerprint must match)
//      and only then marks the new slot to boot. loop() restarts the box, and
//      the batch carries on where it was (power-cut resume).
//
// Safety:
//   - Only this project's releases: the box builds the web address itself from
//     the version number, so no other file can be installed.
//   - HTTPS, checked against the roots in trusted_roots.h.
//   - ROLLBACK. The new firmware starts ON TRIAL. It must run for 2 minutes
//     and, if the cloud is set up, reach the cloud. If it crashes or freezes
//     (the watchdog restarts it) before then, or can't get online within 10
//     minutes, the ESP32 goes back to the old slot by itself. A bad update
//     can't strand a box nobody can get to.

#pragma once
#include <Arduino.h>

class Ota {
public:
  enum class State : uint8_t { Idle, Downloading, Installed, Failed };

  void begin();   // setup(): on trial? news from the last update?

  // Any task: start installing GitHub release `tag` (e.g. "v1.2.1").
  // 200 = started; otherwise an HTTP-style code and why not.
  int request(const char* tag, const char*& why);

  // loop(): decides the trial. cloudNeeded = the cloud is set up;
  // cloudReached = it has connected since this boot.
  void update(bool cloudNeeded, bool cloudReached);

  bool busy() const       { return state_ == State::Downloading; }   // the heater is held off
  bool restartDue() const { return state_ == State::Installed; }     // loop() restarts the box
  bool onTrial() const    { return trial_; }
  const char* stateText() const;
  const char* error() const { return error_; }   // "" = none
  uint8_t percent() const   { return percent_; }
  int16_t httpCode() const  { return httpCode_; }
  const char* tag() const   { return tag_; }

  // A phone message about an update ("updated to v1.2.1", "went back to..."),
  // once; nullptr when there's nothing new.
  const char* takeNews();

private:
  static void taskEntry(void* self);
  void run();                                   // the download task
  void fail(const char* why, int16_t code = 0);
  void setNews(const char* format, ...);

  volatile State state_ = State::Idle;
  volatile uint8_t percent_ = 0;
  volatile int16_t httpCode_ = 0;
  const char* error_ = "";
  char tag_[16] = "";
  bool trial_ = false;
  char news_[160] = "";
  volatile bool newsReady_ = false;
  portMUX_TYPE lock_ = portMUX_INITIALIZER_UNLOCKED;   // two requests at once: only one wins
};
