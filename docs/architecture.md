# Firmware architecture

The firmware is a PlatformIO project for the ESP32 (Arduino-ESP32 core 2.0.x), in [`firmware/`](../firmware). It's about 8,600 lines of C++ in 26 modules.

## Principles
- **Nothing blocks `loop()`.** Every module is a small state machine with `begin()` (once, in `setup()`) and `update()` (every pass). It checks the clock (`millis()`) and does a little work when it's due. A 10 ms sensor wait, a 2 s heater window and a 2 min fan decision all run side by side.
- **One module per part or feature.** `pins.h` says where things are wired, and `config.h` says how to treat them. The live, tunable numbers sit in `settings.h`.
- **Safe defaults everywhere.** Each output is put into a safe state before anything else starts. Each input that can fail has a health state (STARTING / OK / MISSING). A missing reading is `NAN`, never a stale number.

## One pass of `loop()`

| Stage | What |
|---|---|
| **Inputs** | web commands, button, Serial keys, door switch, SHT41, fan rpm, scale |
| **Logic** | faults, the batch state machine, the two-press start, weight progress (which ends the phases), the MANUAL time-out |
| **Outputs** | climate control (the PI loop and the fan controller), interlocks and the heater's 2 s window, LEDs, OLED, saving the batch |
| **Records** | the CSV row, Wi-Fi upkeep, phone alerts, the dashboard snapshot |

The task watchdog reboots the chip if a pass ever takes more than 5 s.

## Tasks and interrupts

| Runs on | What | Talks to `loop()` through |
|---|---|---|
| Core 1, `loop()` | everything above; owns all hardware and state | — |
| Core 1, timer ISR at 10 kHz | samples the fan tach straight from the GPIO input register; a level counts once it's held for 4 samples | two `volatile` counters |
| Core 0, web task (priority 1) | HTTP server: pages, JSON, CSV streaming from LittleFS | a **mutex-guarded snapshot** (`DashState`, `TechState`) and a **command queue** (`WebCmd`) |
| Core 0, ntfy task (priority 0) | HTTPS POST to ntfy.sh, retries with back-off | a **message queue** |
| Core 0, cloud task (priority 0) + esp-mqtt's task | MQTT over TLS: readings, requests, log pieces ([remote.md](remote.md)) | the same snapshot and checked commands as the web task |
| Core 0, update task (priority 0, only while updating) | downloads a GitHub release into the spare slot | `busy()` holds the heater off; `restartDue()` restarts from `loop()` |

**Why the ntfy, cloud and update tasks run at priority 0:** a TLS handshake keeps the CPU busy for about a second. At the same priority as the idle task, the two take turns, so the idle task still feeds the watchdog.

## What survives a restart

| Where | What |
|---|---|
| NVS (Preferences) | the batch (phase, times, start weight), scale zero and calibration, door switch on/off, the 24 tunable settings, the secrets (Wi-Fi, ntfy, cloud login, PIN) and the update being tried |
| LittleFS | one CSV log per batch, plus test logs; the oldest are removed when space runs low |
| RTC memory | the heater's time-limit buckets. They survive a reboot but not a power cut, so a crash loop can't hand out fresh high-heat time |

## Modules

| Module | Role |
|---|---|
| `main.cpp` | setup, the loop stages, interlocks, faults, the two-press start, keys, web commands |
| `batch` · `batch_store` · `batch_log` | the phase state machine, power-cut resume, CSV logging |
| `climate_sensor` · `sht41` (`sht31`, `dht11`) | sensor base class with health tracking; the SHT41 driver with CRC checks |
| `fan` | 25 kHz LEDC PWM, tach ISR, rpm, stall detection |
| `heater` | time-proportioning, leaky-bucket time limits in RTC memory |
| `pi_controller` · `climate_control` | the PI loop with a moving ceiling and bumpless retune; the adaptive humidity controller; warnings |
| `scale` · `progress` · `still_detector` | HX710C bit-banging; robust weighing and phase ends; the stillness check |
| `settings` | the table of live, range-checked settings saved to flash |
| `wifi_link` · `ntfy` · `alerts` | Wi-Fi with back-off, mDNS and NTP; pinned-TLS push messages; the rules for what to send |
| `web_dashboard` (+ `web_page.h`, `web_hood.h`, `web_css.h`) | HTTP server and the two pages; the shared JSON and checked changes |
| `cloud_link` · `ota` · `secret_store` (+ `trusted_roots.h`) | the MQTT link and its PIN; updates from GitHub with rollback; secrets kept in flash, not in the firmware |
| `display` · `status_leds` · `button` · `debounced_input` | the box's own interface |
| `test_run` · `test_log` | test programs on the box (heat ramp, quick, tune, check) and their logs |
| `watchdog` | task watchdog and the reason for the last restart |
