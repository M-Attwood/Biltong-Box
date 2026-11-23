# Changelog

Versions are **`BOX.SOFTWARE.FIX`**:
- the first number is the physical box (a new build is a new number)
- the second is a significant software change
- the third is a bug fix

The running version is shown in the dashboard's footer.

## 1.1.0 — 2026-11-23 · box 1

Changes from what batch 1 showed: phase 1 drips a lot, and with the fan capped at 60 % the air stayed damp.

**Fan and humidity**
- **No fixed fan ceiling.** Every phase now runs from 20 to 100 %.
- **Adaptive humidity controller.** Every 2 minutes it decides on the average humidity *and its trend*:
  - while the humidity keeps climbing, the step doubles (2 → 4 → 8 → 16 %)
  - when the air turns too dry, it steps down and sets a **dry cap** until the humidity is back in the band. Fast, dry air is what case-hardens, so this cap is the guard, not a fixed ceiling.

**Under the hood page (`/hood`)**
- **Controls:** AUTO / MANUAL, heater and fan sliders, the door switch.
- **Live internals:** PI terms, the heater's time-limit buckets, the fan controller's state, scale counts, the batch start's state machine, system, Wi-Fi, notifications and storage.
- **24 live settings:**
  - what you can change: the recipe, the profile targets, the phase rules, the PI gains, the heater time-limit minutes, the fan controller
  - each one is range-checked, saved to flash and logged when changed
  - the PI retunes bumplessly
  - the safety layers are not editable
- **How the web page talks to the box:** the web task only *queues* changes, and `loop()` carries them out with the same functions as the keys.

**Other**
- One shared stylesheet (`/droog.css`), and the version in the dashboard's footer.
- The whole project now lives in one repository: firmware, design, docs, marketing, test logs.
- `secrets.example.h` removed. `secrets.h` is written by hand and never shared.
- **Licence:** now dual-licensed, GPL v3 or a commercial licence (it was MIT). See [LICENSING.md](LICENSING.md).

**Box 1 hardware change (no version bump):** a drain hole and a drip container under the tub (see [docs/hardware.md](docs/hardware.md)).

## 1.0.0 — 2026-11-22 · box 1 · ran batch 1

The first complete firmware, built up step by step:

| Step | What |
|---|---|
| 1–3 | Status LEDs and button, batch phases and profiles, door and lid switches that pause and resume |
| 4 | Scale: HX710C 24-bit ADC, bit-banged, tare and calibration in flash, stuck-DOUT detection |
| 5 | SHT41 sensor (CRC-checked), PWM fan with a tach debounced by a 10 kHz sampling ISR, stall detection |
| 6 | Heater: time-proportioning, interlocks, 35 °C over-temperature fault |
| 7 | The brain: PI temperature loop with anti-windup, humidity band, out-of-reach warnings, robust weighing (minute medians, jumps, drift clamp, temperature compensation, integrity grade), the two-press start, OLED screens, test programs and PC tuning tools |
| 8 | Power-cut resume, watchdog, CSV batch logging to LittleFS |
| 13 | Wi-Fi with back-off, `biltong.local`, NTP clock |
| 14 | Phone notifications through ntfy, from a FreeRTOS task, over TLS pinned to the ISRG roots |
| 15 | The web dashboard: live front panel, progress and climate graphs, phase cards, events, log downloads |
| — | The heater may reach 100 %, but with leaky-bucket time limits kept in RTC memory; 3 quick button presses switch the door switch on and off |
