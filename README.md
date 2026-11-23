<p align="center">
  <img src="docs/images/banner.png" alt="Droog: a smart biltong box" width="100%">
</p>

<p align="center">
  <img alt="ESP32" src="https://img.shields.io/badge/MCU-ESP32-7A1F24?style=flat-square">
  <img alt="C++" src="https://img.shields.io/badge/C%2B%2B-Arduino--ESP32-1E1A18?style=flat-square&logo=cplusplus">
  <img alt="PlatformIO" src="https://img.shields.io/badge/build-PlatformIO-C27F1F?style=flat-square&logo=platformio&logoColor=white">
  <img alt="FreeRTOS" src="https://img.shields.io/badge/RTOS-FreeRTOS-3A68A8?style=flat-square">
  <img alt="Version" src="https://img.shields.io/badge/version-1.2.0-4C7A38?style=flat-square">
  <a href="LICENSING.md"><img alt="License: GPL v3 or commercial" src="https://img.shields.io/badge/license-GPL%20v3%20%7C%20commercial-675E58?style=flat-square"></a>
</p>

<h3 align="center">A smart biltong dryer, designed and built from scratch: embedded firmware, closed-loop climate control, a built-in scale that decides when the meat is done, phone alerts, and a live dashboard that works from anywhere.</h3>

---

**Biltong** is South African air-dried meat. Making it well comes down to three things: keeping the air at the right temperature and humidity for days, never letting it cook, and knowing when it's done. **Droog** (Afrikaans for "dry") automates all three.

You hang the meat, pick wet, medium or dry, and hold the button. The box then:
- runs a three-phase drying recipe, with a heater and fan controlled in closed loop;
- weighs the meat continuously and finishes when the target weight loss is reached;
- messages your phone along the way;
- streams everything to a dashboard, at home or from anywhere, and takes firmware updates over the internet.

| | |
|---|---|
| **10,000+ lines of C++** in 29 firmware modules | **5 FreeRTOS tasks** plus a 10 kHz timer interrupt |
| **2 control loops:** a PI loop for temperature, an adaptive controller for humidity | **5 independent safety layers** on the heater |
| **24-bit load cell** with drift, jump and temperature correction | **TLS everywhere:** phone alerts, a remote dashboard over MQTT, and OTA updates with automatic rollback |
| **3,200 lines of Python** tooling: model fitting, PI tuning, test analysis, a mock server | **First real batch** running on box 1 (v1.0.0) |

---

## The dashboard

Served by the box itself at `http://biltong.local`, in the same brand system as the product page. The browser does all the drawing, so the ESP32 stays free for drying.

<p align="center">
  <img src="docs/images/dashboard-hero.png" alt="Dashboard: phase headline and the live front panel" width="76%">
  &nbsp;
  <img src="docs/images/dashboard-phone-dark.jpg" alt="Dashboard on a phone, dark mode" width="21%">
</p>

<p align="center">
  <img src="docs/images/dashboard-progress.png" alt="Progress chart: weight lost, phase bands, target and forecast" width="100%">
</p>

<p align="center">
  <img src="docs/images/dashboard-climate.png" alt="Climate charts: temperature against the aim, humidity against the band, heater and fan output" width="100%">
</p>

- **Live front panel:** the box's six status LEDs, mirrored using the same rules as the hardware.
- **Progress graph:** weight lost against the target, with a least-squares forecast of when it'll be done.
- **Climate graphs:** temperature against each phase's aim, humidity inside each phase's band, and what the heater and fan did about it.
- **Built-in charting:** SVG drawn by ~80 lines of hand-written JavaScript, so the page needs no library and no internet.

### Under the hood: `/hood`

A second page shows every number the firmware is working with, and lets you drive and tune the box live:

<p align="center">
  <img src="docs/images/hood-live.png" alt="Under the hood: live internals of every subsystem" width="76%">
  &nbsp;
  <img src="docs/images/hood-phone-dark.jpg" alt="Manual controls on a phone" width="21%">
</p>

- **Controls:** AUTO / MANUAL, heater and fan sliders, and the door switch.
- **Live internals:**
  - the PI terms and its moving ceiling
  - the heater's time-limit buckets
  - the fan controller's trend, step size and dry cap
  - the scale's raw counts and integrity grade
  - the batch start's state machine
  - the system: memory, Wi-Fi, notifications and storage
- **24 tunable settings,** range-checked on the device, saved to flash and logged when changed. The recipe, PI gains, heater time limits and fan controller are all adjustable. The safety layers are not.

<p align="center"><img src="docs/images/hood-settings.png" alt="Editable settings, grouped and range-checked" width="100%"></p>

---

## From anywhere: the remote dashboard

The box keeps one TLS connection open to an **MQTT broker** (HiveMQ Cloud). A phone anywhere connects to the same broker, so the box is never opened to the internet. The remote pages are the box's own pages, copied out of the firmware, plus a small script that answers their requests over MQTT.

- **Watch:** live readings, the charts, the logs. A retained message shows the last readings even while the box is offline, and its **last will** says when it went.
- **Change:** Under the hood needs a **PIN**, which the box checks itself. After a wrong PIN, every PIN waits 5 s.
- **Update:** push a version tag, and a GitHub Action builds the firmware and publishes it. The box downloads it into its spare flash slot, checks its SHA-256, and runs it **on trial**. If it crashes or can't get online, the bootloader rolls back by itself.
- **No secrets in public firmware:** release builds never see `secrets.h`. A USB build stores the logins in the box's flash.

How it works and how to set it up: [docs/remote.md](docs/remote.md).

## How it works

### System

```mermaid
flowchart LR
  PSU["12 V 10 A supply"] --> BRK["10 A resettable breaker"] --> BUS["+12 V / GND bus"]
  BUS --> BUCK["5 V buck"] --> MCU["ESP32 · FireBeetle 2<br/>16 MB flash · 2 MB PSRAM"]
  BUS --> MOS["MOSFET module"] --> PADS["2 × 30 W heater pads"]
  BUS --> FAN["80 mm 4-wire PWM fan"]
  MCU -- "time-proportioned 2 s window" --> MOS
  MCU -- "25 kHz PWM" --> FAN
  FAN -- "tach: RC filter + 10 kHz debounce" --> MCU
  SHT["SHT41 temperature + humidity"] -- "I²C, CRC-checked" --> MCU
  LC["10 kg bar load cell"] --> HX["HX710C 24-bit ADC"] -- "bit-banged serial" --> MCU
  OLED["0.91 in OLED"] -- "I²C" --- MCU
  IO["button · 6 LEDs · door reed switch"] --- MCU
  MCU -- "Wi-Fi" --> NET(("home network"))
  NET --> WEB["browser: biltong.local"]
  NET -- "HTTPS" --> NTFY["ntfy.sh → phone"]
  NET -- "MQTT over TLS" --> MQ(("HiveMQ Cloud")) --> REM["phone anywhere:<br/>remote dashboard"]
  NET -- "HTTPS" --> GHR["GitHub releases:<br/>OTA firmware"]
```

### Firmware: a loop that never blocks, plus helpers

```mermaid
flowchart TB
  subgraph C1["Core 1 · loop() · never blocks"]
    direction LR
    IN["Inputs<br/>button · keys · door · SHT41<br/>fan rpm · scale · web commands"] --> LOG["Logic<br/>faults · batch phases<br/>weight progress"] --> OUT["Outputs<br/>PI + fan controllers · interlocks<br/>heater window · LEDs · OLED · save"] --> REC["Records<br/>CSV log · phone alerts<br/>dashboard snapshot"]
  end
  subgraph C0["Core 0 · FreeRTOS tasks"]
    WEB["web task<br/>HTTP server · JSON · CSV streaming"]
    NT["ntfy task<br/>TLS · retries with back-off"]
    CL["cloud task + esp-mqtt<br/>TLS · requests · log pieces"]
    OTA["update task<br/>download · SHA-256 check"]
  end
  ISR["hardware timer ISR · 10 kHz<br/>fan tach sampling"] --> IN
  REC -- "snapshot under a mutex" --> WEB
  WEB -- "commands via a queue" --> IN
  REC -- "messages via a queue" --> NT
  REC -- "snapshot under a mutex" --> CL
  CL -- "commands via a queue" --> IN
  OTA -- "busy: heater held off" --> OUT
  WDT["task watchdog · 5 s"] -.- C1
```

- **One loop, never blocked:** `loop()` owns all the hardware and state.
- **Slow work runs elsewhere:** anything that can take seconds (a TLS handshake, streaming a 300 KB log) runs in a FreeRTOS task on the other core.
- **Tasks share nothing directly:** they talk to the loop only through a **mutex-guarded snapshot** (reading) and **queues** (writing), so the web page can never catch the firmware half-way through a change.

### The control system

<p align="center"><img src="docs/images/control-loops.png" alt="Two control loops: a PI temperature loop through time limits and interlocks to the heater, and an adaptive humidity controller to the fan" width="100%"></p>

- **Temperature:** a PI controller, lambda-tuned from a measured step response.
  - It runs every 10 s on a 10 s average and drives the heater through a 2-second time-proportioning window.
  - **Anti-windup** follows a *moving* ceiling: the heater's time limits lower the maximum to 80 % or 60 % for a while, and the integral never winds up against them.
  - AUTO ↔ MANUAL switching and live retuning are **bumpless**.
- **Humidity:** an adaptive stepper on the 2-minute average **and its trend**.
  - While humidity keeps climbing, the fan's step doubles (2 → 4 → 8 → 16 %).
  - When the air turns too dry it backs off and sets a **dry cap** until the humidity recovers. Fast, dry air is what case-hardens biltong, so this cap, rather than a fixed ceiling, is the guard.
- **Coupling:** temperature has priority. The fan won't speed up for humidity while the heater is flat out and the air is still cold.
- **Out-of-reach detection:** warnings such as "heater at its limit, air still too cold" are raised with time hysteresis, so a slow batch always has a stated reason.

### Safety engineering

No mains voltage enters the box. The 60 W heater sits behind five independent layers:

| # | Layer | Protects against |
|---|---|---|
| 1 | 10 kΩ pull-down on the MOSFET input | MCU booting, crashed, flashing or unplugged → heater **off** |
| 2 | Interlocks that need **positive proof**: sensor OK, fan measured ≥ 200 rpm, door shut, no fault | No airflow, blind control, door open |
| 3 | 35 °C air ceiling with 2 °C hysteresis → FAULT 3 | Cooking the meat |
| 4 | Leaky-bucket time limits: above 80 % for 10 min, above 60 % for 30 min, **kept in RTC memory** so a reboot can't reset them | Heat building up at the pads and the plastic tub |
| 5 | Task watchdog (5 s) and a 10 A breaker | A frozen loop, a short circuit |

When the hardware fails, it fails safe:
- **The board crashes:** the heater goes **off** and the fan goes to **full speed**, using the fan's own pull-up. Both are deliberate.
- **The sensor is missing, or the fan stalls:** this raises a coded fault on the LEDs, a phone alert and a dashboard banner. The box recovers by itself once the part is back.

---

## Engineering challenges

<details open>
<summary><b>A tachometer that read 15,000 rpm</b></summary>

- **The problem:** the PWM fan's motor driver puts ~20 kHz noise on its open-collector tach line, and the first readings were nonsense.
- **The fix, in three steps:**
  1. Found a **missing shared ground** between the logic and 12 V sides.
  2. Added a **4.7 kΩ / 100 nF RC filter**.
  3. Replaced edge interrupts with a **10 kHz hardware-timer ISR** that reads the GPIO input register directly and only accepts a level after 4 equal samples (0.4 ms).
- **The result:** readings now track the fan's datasheet curve. A stall is flagged after 5 s below 200 rpm.
</details>

<details open>
<summary><b>Weighing you can trust for 4 days</b></summary>

- **The hardware:** a 10 kg bar cell read by a 24-bit HX710C.
  - The ADC is **bit-banged inside a critical section**: SCK held high for more than 60 µs powers the chip down.
  - The 24-bit result needs **two's-complement sign extension**.
  - A **stuck-DOUT check** catches a dead or shorted amplifier that would otherwise read a perfect, wrong zero.
- **Making it reliable over days:**
  - minute medians
  - **jump detection** (a strip falling off)
  - a drift clamp
  - **temperature compensation**: −5.1 g/°C, measured on the real box
  - an integrity grade (G / F / P) that hands over to time-based rules when the weighing can't be trusted
  - a two-press start that waits until the reading is still before taking the zero and the start weight
</details>

<details open>
<summary><b>Real-time behaviour on a dual-core MCU</b></summary>

- **Rule:** nothing in `loop()` blocks. Every module is a small state machine scheduled on `millis()`.
- **TLS on core 0:** notifications run in a task at **priority 0**, the same as the idle task. The crypto maths (~1 s) shares the core instead of starving the idle task and tripping the watchdog.
- **The web server** streams log files straight from LittleFS in its own task.
- **Crossing between tasks:** a FreeRTOS mutex guards the readings and a queue carries commands back to `loop()`.
</details>

<details open>
<summary><b>Secure, private IoT</b></summary>

- **Pinned TLS:** notifications go over TLS to the **ISRG roots**, verified against ntfy.sh's live certificate chain. Nobody on the network can impersonate the server.
- **Secrets stay local:** Wi-Fi credentials and the notification topic live in an untracked header and never touch the repository.
- **Never blocks the box:** Wi-Fi reconnects with exponential back-off, and the box dries exactly the same with or without a network.
</details>

<details open>
<summary><b>Data-driven tuning</b></summary>

- **Test programs on the box itself:** heat ramp, a 30-minute quick test, a 3-hour step-response tune and a closed-loop check. Each logs to flash.
- **Python tooling** pulls the log over USB and fits a first-order-plus-dead-time model of the box. It then recommends PI gains (lambda tuning) and scores a check run as *good*, *too slow* or *too twitchy*.
- **A mock server** (`firmware/tools/dashboard_mock.py`) serves both web pages with fake but realistic data, so the UI is developed and tested on a PC.
</details>

---

## Testing and validation

Every feature is tested on the bench before it's trusted in a batch. [`LATER.md`](LATER.md) is the running test log: each open test with what's known and the exact steps.

<p align="center"><img src="test_logs/quick_2026-11-20_quick.png" alt="Quick test: base, heat step, PI hold and cool-down" width="80%"></p>

**Quick test, 20 Nov 2026** ([summary](test_logs/quick_2026-11-20_summary.txt)): the heater, the PI hold, logging and the log fetch all passed.
- **PI hold:** held within 0.2 °C of a 27.16 °C aim.
- **Scale noise:** ±0.1 g between rows.
- **Verdict:** ready for the overnight tune.

**Test status:** ✅ = done on the real hardware or tooling, ⏳ = next on the list (the steps are in LATER.md).

| Area | Test | Status |
|---|---|---|
| Fan | rpm against duty at 20 / 40 / 70 / 100 %, against the datasheet range | ✅ |
| Fan | the tach noise fix: shared ground, RC filter, sampling debounce | ✅ |
| Fan | a stall by holding the blades | ⏳ |
| Heater | switching, plus the pull-down: unplugged means off | ✅ |
| Heater | interlock: fan at 0 % blocks the heat | ✅ |
| Heater | the over-temperature trip, the door interlock in the tub | ⏳ |
| Scale | raw readings, then calibration with a 1.4 kg known mass | ✅ |
| Scale | noise of ±0.1 g between rows (quick test) | ✅ |
| Climate control | the quick test: heat step, PI hold, cool-down | ✅ |
| Climate control | the 3 h tune test, then the closed-loop check | ⏳ |
| Climate control | fake-box simulations of the tuning maths (`make_fake_test.py`) | ✅ |
| Connectivity | Wi-Fi, `biltong.local` and the dashboard on the box | ✅ |
| Web UI | both pages against the mock: desktop, phone, dark mode, controls, range checks, reset | ✅ |
| v1.1.0 | the adaptive fan controller and the Under the hood page on the box | ⏳ (after batch 1) |
| Firmware | every change builds warning-free before it's committed | ✅ |

---

## Learning from every batch

Every batch is a data set:
- **What's logged:** a row every minute, to the box's own flash, with air temperature, humidity, weight, % lost, the weighing's integrity grade, heater and fan output, and every event and warning.
- **How much is kept:** the last 30 batches. Each one downloads from the dashboard as a CSV.

That record is how Droog gets better the more it's used:

| What the logs feed | What improves |
|---|---|
| **The "done around" forecast.** Today it fits the live weight curve. Past batches of the same profile will teach it the real shape of the drying curve, which slows down as the meat dries | prediction accuracy |
| **PI tuning.** The tune and check tests fit a model of the box from logged step responses and recommend new gains | temperature control |
| **Phase lengths.** How long each phase really took, per profile, sets better phase times and better fallback hours for running without a scale | consistency, from batch to batch |
| **Scale corrections.** The temperature drift (−5.1 g/°C so far) and the end-of-batch zero check, measured over real batches | weighing accuracy |
| **Energy per batch,** worked out from how long the heater ran | running cost |

The logging, the downloads and the PC analysis tools are built. Using past batches to learn the drying curve and the phase times is next on the [roadmap](ROADMAP.md).

---

## Hardware

| Part | Role |
|---|---|
| DFRobot **FireBeetle 2 ESP32-E** (16 MB flash, 2 MB PSRAM) | the controller |
| **SHT41** (I²C) | air temperature and humidity, CRC-checked |
| **10 kg bar load cell + HX710C** 24-bit ADC | weighs the hanging meat |
| **2 × 30 W silicone heater pads** on a MOSFET module | 60 W of heat, time-proportioned |
| **Foxconn PVA080G12Q** 80 mm 4-wire PWM fan | airflow, with its speed measured |
| 12 V 10 A supply, 10 A resettable breaker, 5 V buck | power |
| 0.91″ OLED, 6 status LEDs, a button, a door reed switch | the box's own interface |
| 100 L storage tub with a hook board and drip tray | the drying chamber |

<p align="center"><img src="design/SCHEMATIC.svg" alt="Wiring schematic" width="100%"></p>

- **[Wiring schematic and pin map](design/SCHEMATIC.md):** every part, net and pin.
- **[Build guide](design/FINAL_BUILD.md):** the box, step by step, with a full parts list.
- **[Design calculations](design/DESIGN_CALCS.md):** heat balance, airflow, load-cell sizing, safety factors.

---

## Repository

```
firmware/         PlatformIO project: the ESP32 firmware
  src/ include/   one module per part or feature: sensors, fan, heater, scale, batch,
                  climate control, progress, logging, Wi-Fi, notifications, web server
  tools/          Python: log fetch, model fit, PI tuning, test analysis, dashboard mock,
                  the remote pages' builder; remote_test/: a local broker and pretend box
design/           schematic, build guide, calculations, drawings
docs/             deep dives and images
  remote/         the remote dashboard (GitHub Pages), made from the box's own pages
.github/          the release workflow: tag -> firmware.bin on a GitHub release
marketing/        the Droog product page and brochure
test_logs/        real test data, plots and summaries
PLAN.md           the original plan and drying recipe
LATER.md          the engineering log: every open test and parked issue
ROADMAP.md        what's next
CHANGELOG.md      what changed in each version
LICENSE           GNU GPL v3   ·   LICENSING.md: the dual licence (GPL v3 or commercial)
```

**Deep dives:**
- [Firmware architecture](docs/architecture.md)
- [Control system](docs/control-system.md)
- [Testing](docs/testing.md)
- [Hardware](docs/hardware.md)
- [Dashboard](docs/dashboard.md)
- [Remote access and OTA updates](docs/remote.md)

## Build it

```bash
git clone https://github.com/M-Attwood/Biltong-Box.git
cd Biltong-Box/firmware
pio run -t upload        # build and flash over USB (PlatformIO)
pio run -e release       # the firmware for GitHub releases: no secrets inside
pio device monitor       # the Serial console: the boot banner lists the keys
```

For Wi-Fi, phone alerts and remote access, create `firmware/include/secrets.h` yourself. It's ignored by git; without it the box works offline. A USB build copies it into the box's flash, so release firmware (built without it) keeps working.

```cpp
#pragma once
#define WIFI_SSID     "your-network"          // 2.4 GHz
#define WIFI_PASSWORD "your-password"
#define NTFY_TOPIC    "a-long-random-topic"   // subscribe to it in the ntfy app
#define MQTT_HOST     "abc123.s1.eu.hivemq.cloud"   // remote access: docs/remote.md
#define MQTT_USER     "the box's user name"
#define MQTT_PASS     "the box's password"
#define HOOD_PIN      "your PIN"              // Under the hood, remotely
```

## Versions

**`BOX.SOFTWARE.FIX`**: the first number is the physical box, the second a significant software change, the third a bug fix. The running version is in the dashboard footer.

| Version | What |
|---|---|
| **1.0.0** | Box 1, the first real batch |
| **1.1.0** | No fixed fan ceiling, an adaptive humidity controller, the Under the hood page with live settings |
| **1.2.0** | Truly remote: the dashboard from anywhere over MQTT, a PIN for Under the hood, OTA updates from GitHub with rollback |
| **2.0.0** | The next box, built on what box 1 taught (below) |

See [CHANGELOG.md](CHANGELOG.md) for the details.

### What box 2 will improve
- **Better drainage.**
  - Batch 1 showed that phase 1 drips a lot, and the puddle keeps the air damp.
  - Box 2 gets a sloped floor or drip funnel into a proper drain fitting, with a water trap and a catch bottle outside the box.
  - On box 1, the drilled hole is a stopgap.
- **A sturdier scale mount.**
  - Box 2 gets a rigid metal mount for the load cell, fixed to a frame instead of a wooden batten in a flexible plastic wall.
  - It also gets an overload stop, and the fan on rubber mounts.
  - Less drift and fewer jumps mean the weight-based "done" can be trusted sooner, and the firmware's corrections have less to fix.
- **A hardware thermal cut-off** on the heater, before any insulation goes on.
- **A soldered control board** in place of jumper wires.
- **More in the [roadmap](ROADMAP.md):** a viewing window, an internal stir fan, insulation.

## Licence

Droog is **dual-licensed** ([details](LICENSING.md)):
- **Open source, under the [GNU GPL v3](LICENSE).** Free to use, change and share, but you must credit the author, and any changes or devices you share must come with their full source under the same licence.
- **Commercial licence.** Want to use Droog in a closed-source or commercial product? Contact me through [@M-Attwood](https://github.com/M-Attwood) for a commercial licence.

---

<p align="center">
  <img src="docs/images/marketing-page.png" alt="The Droog product page" width="90%"><br>
  <sub>The <a href="marketing/droog.html">Droog product page</a> that the dashboard's look comes from.</sub>
</p>

<p align="center">
  Designed, built and programmed by <b>Michael Attwood</b> · <a href="https://github.com/M-Attwood">@M-Attwood</a><br>
  <sub>Copyright © 2026 Michael Attwood · dual-licensed: <a href="LICENSE">GPL v3</a> or <a href="LICENSING.md">commercial</a></sub>
</p>
