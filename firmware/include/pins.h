// pins.h - which wire goes to which pin.
// The full wiring (every part, every net) is in design/SCHEMATIC.md.
// We only add a pin here once a lesson actually uses it.

#pragma once

// --- LED row (left to right on the front panel) ---
constexpr int PIN_LED_POWER  = 25;  // board label D2  - green
constexpr int PIN_LED_PHASE1 = 26;  // board label D3  - amber
constexpr int PIN_LED_PHASE2 = 14;  // board label D6  - amber
constexpr int PIN_LED_PHASE3 = 13;  // board label D7  - amber
constexpr int PIN_LED_DONE   = 4;   // board label D12 - blue
constexpr int PIN_LED_FAULT  = 2;   // board label D9  - red (also the on-board LED)

// --- Button ---
constexpr int PIN_BUTTON = 15;      // board label A4 - the other side of the button goes to GND

// --- Door reed switch ---
// GPIO 36 is INPUT-ONLY and has NO internal pull-up:
// the pull-up resistor must be on the switch module (or added externally).
constexpr int PIN_DOOR_SWITCH = 36; // board label A0
// GPIO 39 (board label A1) is spare: it was the tray switch, which the tub doesn't have.

// --- I2C bus: SHT41 temperature/humidity sensor (0x44), later the OLED (0x3C) ---
constexpr int PIN_I2C_SDA = 21;     // board label SDA
constexpr int PIN_I2C_SCL = 22;     // board label SCL

// --- DHT11 (retired: the SHT41 replaced it) ---
// It used to borrow the SDA pin. Kept so the old driver still compiles; not wired.
constexpr int PIN_DHT11 = 21;       // board label SDA

// --- Scale (Makerverse load cell amplifier, HX710C) ---
constexpr int PIN_HX_SCK  = 19;     // board label MISO - amplifier "Sclk" (we drive the clock)
constexpr int PIN_HX_DOUT = 34;     // board label A2   - amplifier "Dout" (input-only pin; the chip drives it).
                                    // 10k pull-up to 3.3 V (R9): an unplugged wire reads HIGH = "never ready"

// --- Heater (MOSFET module TRIG/PWM input) ---
// 10k pull-down fitted ACROSS the module's TRIG/PWM and GND pins, so the heater
// is OFF whenever this pin isn't being driven (boot, upload, crash, unplugged).
constexpr int PIN_HEATER = 18;      // board label SCK

// --- Fan (4-pin PC fan) ---
constexpr int PIN_FAN_PWM  = 23;    // board label MOSI - fan pin 4, blue
constexpr int PIN_FAN_TACH = 35;    // board label A3   - fan pin 3, yellow. INPUT-ONLY: 4.7k pull-up to 3.3 V + 100 nF to GND
