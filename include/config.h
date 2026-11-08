// config.h - settings that depend on WHICH parts are fitted and how they behave.
// pins.h says where things are wired; this file says how to treat them.

#pragma once
#include <Arduino.h>

// --- Lid switch (Mini reed module, KY-021) ---
// The module's resistor pulls the pin HIGH; the magnet closes the reed and
// pulls it LOW. So "magnet present" (= lid ON) reads LOW.
constexpr bool LID_SWITCH_ACTIVE_LOW = true;

// --- Tray switch (reed module with comparator, KY-025) ---
// Not connected yet. While false, the tray is assumed to be IN, and pin A1 is
// ignored (an unconnected input-only pin "floats" and reads random values).
constexpr bool TRAY_SWITCH_FITTED     = false;
constexpr bool TRAY_SWITCH_ACTIVE_LOW = true;   // check this when it's fitted

// Reed switches bounce like buttons, and the lid gets wobbled as it goes on.
constexpr uint32_t REED_DEBOUNCE_MS = 50;
