// status_leds.h - drives the 6-LED status row without blocking.
//
// Each LED is given a MODE, and update() (called every loop) works out
// whether it should be lit right now:
//   Off   - always off
//   On    - always on
//   Blink - 0.5 s on / 0.5 s off (all blinking LEDs flash in sync)
//   Code  - a blink code: N short flashes, a pause, repeat (for fault numbers)

#pragma once
#include <Arduino.h>

// The six LEDs, left to right on the front panel.
enum class Led : uint8_t { Power, Phase1, Phase2, Phase3, Done, Fault };
constexpr uint8_t LED_COUNT = 6;

class StatusLeds {
public:
  enum class Mode : uint8_t { Off, On, Blink, Code };

  void begin();                                     // call once in setup()
  void set(Led led, Mode mode, uint8_t code = 0);   // code only matters for Mode::Code
  void allOff();
  void update();                                    // call every loop()

private:
  struct Channel {
    uint8_t  pin;
    Mode     mode;
    uint8_t  code;    // number of flashes for Mode::Code
    uint32_t since;   // millis() when this mode started (so a code always starts at flash 1)
  };
  Channel ch_[LED_COUNT];

  static bool blinkLevel(uint32_t now);
  static bool codeLevel(uint32_t elapsed, uint8_t code);
};
