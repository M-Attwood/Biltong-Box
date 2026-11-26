# Changelog

Versions are **`BOX.SOFTWARE.FIX`**:
- the first number is the physical box (a new build is a new number)
- the second is a significant software change
- the third is a bug fix

The running version is shown in the dashboard's footer.

## 1.2.0 — 2026-11-26 · box 1

Rebuilt from batch 1's log ([findings](test_logs/batch_0005_findings.md)), and tried on a model of the box first ([control system](docs/control-system.md)).

**Heating and humidity**
- **No heater time limits.** In batch 1 they held the heater at 60 % for most of Drying 2, with the air 1–2.5 °C under its aim for 37 % of the batch. The 35 °C ceiling, the interlocks and the watchdog remain.
- **Heat and air decided together.** Every 2 min, one move, with the heater in mind:
  - too damp: aim up to 2 °C warmer while the heater has room; **less** air when it's flat out (more only cooled the box: checked, and undone if it made it damper), except in Drying 1, where the meat is wettest and dripping, so the damp is inside and air comes first; otherwise more air
  - too dry: less air with a dry cap, then aim up to 2 °C cooler
- **Simulated before the box** (`tools/climate_sim.py`).
  - The model reproduces batch 1's weight to 4.5 g rms and includes the drip puddle.
  - 45 % lost is reached ~16 h sooner than batch 1's firmware, averaged over 10 room and fan cases. It stays stable when the uncertain physics are halved or doubled.
- **Batch 1's own weather, replayed** (rebuilt from its log; the model reproduces the real batch to 0.2 °C and 0.6 % RH):
  - Drying 2 ends ~10 h sooner, and the meat is 2 points further on (46.6 % vs 44.6 %) when the strip came off.
  - 52 % is still out of reach in that weather.
- **Drying 1's 23 °C is a floor:** it heats only a colder room and never warns "too warm".

**Weight**
- **Meat taken off or hung on** (a step of 30 g or more that stays) rescales the start weight, so "% lost" carries on. In batch 1, the strip taken off made the weighing POOR and the timed rule ended the batch at about 45 %.
- **The drying-curve forecast:** `floor + A·e^(−t/τ)`, refitted hourly on the last 24–36 h.
  - It drives the dashboard's "done around", and a **GOAL_HIGH** notice when the target is out of reach in this air. Replayed on batch 1, that came at 56 h.
  - **Stalled:** out of reach and under 1.5 points in 24 h ends the phase (a setting; 0 = never).

**Warnings and the log**
- **Notices:** AIR_DAMP (was RH_HIGH, on 96 % of batch 1) and GOAL_HIGH are said once, and don't make the OLED jump.
- **TEMP_LOW** now means flat out with the fan at its minimum.
- **The log** gains `clock`, `aim_c`, `fan_rpm` and `plateau_pct`. The start row names the profile, its target and the start weight. The dashboard reads the columns by name, so older logs still work.

**Tools**
- `analyse_batch.py`: a finished batch's chart, numbers and drying fit.
- `climate_sim.py`: the controller comparison.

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
