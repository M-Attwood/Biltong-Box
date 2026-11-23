// wifi_link.h - joins the home Wi-Fi, keeps the connection alive, and gives the
// box a name (biltong.local) and the real time of day. Step 13.
//
// Non-blocking, like everything else: begin() starts the first try and update()
// looks after it from loop(). The box dries exactly the same with or without
// Wi-Fi - nothing in the drying or the safety depends on it.
//
//   OFF         no Wi-Fi name (never flashed with include/secrets.h): Wi-Fi never starts
//   CONNECTING  trying to join; gives up after WIFI_CONNECT_TIMEOUT_MS
//   WAITING     a pause before the next try: 5 s, then 10, 20 ... up to 5 min
//   CONNECTED   has an IP address; biltong.local and the clock are running
//
// The Wi-Fi name and password live in include/secrets.h, which YOU create (the
// README shows its lines). .gitignore keeps it out of git, so the password
// never ends up in the project's history. A USB build copies it into the
// box's flash (secret_store.h), and the Wi-Fi reads it from there.

#pragma once
#include <Arduino.h>

class WifiLink {
public:
  enum class State : uint8_t { Off, Connecting, Waiting, Connected };

  void begin();         // call once in setup()
  void update();        // call every loop()
  void printStatus();   // the 'n' key: name, IP address, signal, clock

  State state() const     { return state_; }
  bool  connected() const { return state_ == State::Connected; }
  bool  timeValid() const { return timeValid_; }   // the clock has been set from the internet

private:
  void startAttempt();
  void onConnected();

  State    state_        = State::Off;
  uint32_t stateSinceMs_ = 0;       // when the current state began
  uint32_t retryMs_      = 0;       // the wait before the next try (doubles each failure)
  bool     mdnsStarted_  = false;
  bool     clockStarted_ = false;
  bool     timeValid_    = false;
};
