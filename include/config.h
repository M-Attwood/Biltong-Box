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

// --- Saving (power-cut resume) ---
// While drying, save the phase time this often. A power cut loses at most this
// much drying time. Phase/profile changes are always saved straight away.
constexpr uint32_t SAVE_PERIOD_MS = 60000;   // 1 minute

// --- Batch log (CSV files in flash) ---
constexpr uint32_t LOG_PERIOD_MS      = 60000;        // a row every minute while running
constexpr unsigned LOG_MAX_FILES      = 30;           // keep at most this many batches
constexpr size_t   LOG_MIN_FREE_BYTES = 400 * 1024;   // room for one long batch (~5 days ≈ 300 KB)

// --- Watchdog ---
// If loop() stops running for this long, the chip reboots itself.
constexpr uint32_t WATCHDOG_TIMEOUT_S = 5;
