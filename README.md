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

<h3 align="center">A smart biltong dryer, designed and built from scratch: embedded firmware, closed-loop climate control, a built-in scale that decides when the meat is done, phone alerts and a live web dashboard.</h3>

---

**Biltong** is South African air-dried meat. Making it well comes down to three things: keeping the air at the right temperature and humidity for days, never letting it cook, and knowing when it's done. **Droog** (Afrikaans for "dry") automates all three.

You hang the meat, pick wet, medium or dry, and hold the button. The box then:
- runs a three-phase drying recipe, with a heater and fan controlled in closed loop;
- weighs the meat continuously and finishes when the target weight loss is reached;
- messages your phone along the way;
- streams everything to a dashboard on your home Wi-Fi.

| | |
|---|---|
| **8,600+ lines of C++** in 26 firmware modules | **3 FreeRTOS tasks** plus a 10 kHz timer interrupt |
| **Coupled climate control:** a PI loop for temperature, and a controller that moves the fan and the aim together | **4 independent safety layers** on the heater |
| **24-bit load cell** with drift, jump and temperature correction | **TLS-secured** push notifications, and a web dashboard served by the box |
| **3,200 lines of Python** tooling: model fitting, PI tuning, test analysis, a mock server | **Box 1 built and run:** an 89 h batch, logged a minute at a time, analysed, and fed back into v1.2.0 |

---

## Box 1

<p align="center">
  <img src="docs/images/box1/box1-closed.jpg" alt="Box 1 running with the door shut: the fan, the breadboard, the status LEDs and the OLED on top of the tub" width="32%">
  <img src="docs/images/box1/box1-batch1.jpg" alt="Batch 1 hanging from the hook board, which is bolted under the 10 kg load cell" width="32%">
  <img src="docs/images/box1/box1-inside.jpg" alt="The empty chamber after batch 1: load cell and hook board at the top, heater pads low on the side walls" width="32%">
  <br>
  <sub>Running, door shut · batch 1 hanging from the scale (23 Nov 2026) · the chamber after batch 1</sub>
</p>

<p align="center">
  <img src="docs/images/box1/box1-electronics.jpg" alt="The electronics on top of the tub: FireBeetle ESP32, status LEDs, OLED, HX710 amplifier and the 80 mm PWM fan" width="48%">
  <img src="docs/images/box1/box1-vs-store-bought.jpg" alt="Box 1 beside a store-bought biltong maker" width="48%">
  <br>
  <sub>The electronics on top of the tub · box 1 beside a store-bought biltong maker</sub>
</p>

- **The chamber:** a 100 L storage tub stood on its end, with its lid as the door. The meat hangs from a hook board bolted under a **10 kg load cell**, so only the meat and its hooks are weighed.
- **Heat and air:** two 30 W silicone pads sit low on the side walls, beside the screened air intakes. The 80 mm fan on top pulls the warm air up past the meat and out.
- **The electronics:** an ESP32 on a breadboard on top of the tub, with the six status LEDs and the OLED along the front edge. Box 1 is the working prototype; [box 2](#what-box-2-will-improve) gets a soldered board.
- **The store-bought maker** beside it is a fan, a light and an on/off switch. It measures nothing, so it can't tell when the meat is done.
- **Every part,** where it came from and what it cost: the [bill of materials](BOM.md).

---

## Batch 1: the first real run

**89 hours, 1.5 kg of meat, firmware v1.0.0, logged once a minute (5,361 rows).** The log was then analysed on a PC, and what it showed rebuilt the climate control in v1.2.0.

<p align="center"><img src="test_logs/batch_0005_analysis.png" alt="Batch 1 over 89 hours: meat weight with the drying fit and the target, air temperature, heater, humidity against its band, fan, and drying rate" width="85%"></p>

| Phase | Hours | Air °C (aim) | RH % (band) | Heater | Lost by the end |
|---|---|---|---|---|---|
| Drying 1 | 12.0 | 24.5 (23.0) | 76 (50–60) | 0 % | 9.5 % |
| Drying 2 | 59.1 | 26.2 (27.5) | 61 (40–50) | 62 % | 41.7 % |
| Finishing | 18.2 | 25.1 (25.0) | 61 (45–55) | 33 % | 44.6 % |

**What the data showed:**
- **The air was too damp, all batch.** The humidity never reached its band, and the fan sat at its ceiling 96–98 % of the time. A drying-curve fit (`W = 783 g + A·e^(−t/35 h)`, within ±3.3 g) showed the meat heading for about 48–51 % lost in that air. So the 52 % target was at the edge, and days away.
- **The heater ran out of headroom.** The PI loop held 27.4 ± 0.2 °C for 15 h. Then the heater's time limits held it at 60 %, and the air sat 1–2.5 °C under its aim for 37 % of the batch.
- **Taking a strip off ended the batch.** A 152 g step at 88.7 h dropped the weighing grade to POOR, the timed rule took over, and the box said DONE. The meat still hanging was at about 45–46 %.
- **The scale held up:** within ±3.3 g of the curve for 89 h, with 13.7 g of zero drift from the mount creeping.
- **Energy:** the heater used 2.6 kWh, about $0.80.

**What changed because of it:**
- **Firmware v1.2.0:**
  - no heater time limits
  - heat and air decided together
  - meat taken off is handled: the start weight is rescaled, not counted as drying
  - the drying-curve forecast, which warns early when the target is out of reach
  - a richer log
- **Tested on a model before the box.** The model rebuilds batch 1's own weather from its log, and reproduces batch 1's weight to 4.5 g rms. In that weather, v1.2 ends Drying 2 at ~60 h instead of 71 h, and reaches 45 % lost at ~75 h instead of ~95 h.
- **Hardware:** early on, the drip puddle added to the damp. Box 2 gets proper drainage ([what box 2 will improve](#what-box-2-will-improve)).

<details>
<summary><b>Batch 1 replayed with v1.2, on the model</b></summary>

<p align="center"><img src="docs/images/batch1_replay.png" alt="Batch 1 real, the model running v1.0, and the model running v1.2, in batch 1's own weather" width="100%"></p>

Grey is the real batch, blue the model running batch 1's firmware (the check), and red the model running v1.2 in the same weather. The details are in [the control system](docs/control-system.md#batch-1-again-with-v12).

</details>

**The data:**
- [The full log (CSV)](test_logs/batch_0005.csv)
- [Per-phase summary](test_logs/batch_0005_summary.txt)
- [All the findings](test_logs/batch_0005_findings.md), with the corrections from a second look
- [A guide to the test logs](test_logs/README.md): what each file and column is

The chart and the summary come from [`analyse_batch.py`](firmware/tools/analyse_batch.py).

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
  - the PI terms, and the climate controller's state: aim shift, heat and dry caps, its last decision
  - the drying-curve forecast
  - the fan controller's trend, step size and dry cap
  - the scale's raw counts and integrity grade
  - the batch start's state machine
  - the system: memory, Wi-Fi, notifications and storage
- **24 tunable settings,** range-checked on the device, saved to flash and logged when changed. The recipe, PI gains and climate controller are all adjustable. The safety layers are not.

<p align="center"><img src="docs/images/hood-settings.png" alt="Editable settings, grouped and range-checked" width="100%"></p>

---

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
```

### Firmware: a loop that never blocks, plus three helpers

```mermaid
flowchart TB
  subgraph C1["Core 1 · loop() · never blocks"]
    direction LR
    IN["Inputs<br/>button · keys · door · SHT41<br/>fan rpm · scale · web commands"] --> LOG["Logic<br/>faults · batch phases<br/>weight progress"] --> OUT["Outputs<br/>PI + fan controllers · interlocks<br/>heater window · LEDs · OLED · save"] --> REC["Records<br/>CSV log · phone alerts<br/>dashboard snapshot"]
  end
  subgraph C0["Core 0 · FreeRTOS tasks"]
    WEB["web task<br/>HTTP server · JSON · CSV streaming"]
    NT["ntfy task<br/>TLS · retries with back-off"]
  end
  ISR["hardware timer ISR · 10 kHz<br/>fan tach sampling"] --> IN
  REC -- "snapshot under a mutex" --> WEB
  WEB -- "commands via a queue" --> IN
  REC -- "messages via a queue" --> NT
  WDT["task watchdog · 5 s"] -.- C1
```

- **One loop, never blocked:** `loop()` owns all the hardware and state.
- **Slow work runs elsewhere:** anything that can take seconds (a TLS handshake, streaming a 300 KB log) runs in a FreeRTOS task on the other core.
- **Tasks share nothing directly:** they talk to the loop only through a **mutex-guarded snapshot** (reading) and **queues** (writing), so the web page can never catch the firmware half-way through a change.

### The control system

<p align="center"><img src="docs/images/control-loops.png" alt="The control system: a PI temperature loop through the interlocks to the heater, and a climate brain that moves the fan and a warm/cool shift of the aim together" width="100%"></p>

- **Temperature:** a PI controller, lambda-tuned from a measured step response.
  - It runs every 10 s on a 10 s average and drives the heater through a 2-second time-proportioning window.
  - **Anti-windup**, and no heater time limits since v1.2.0: in batch 1 they held the heater at 60 % for most of Drying 2.
  - AUTO ↔ MANUAL switching and live retuning are **bumpless**.
- **Humidity, decided with the heater (v1.2.0).** Warm air holds more water, and more air also carries heat out. So every 2 minutes **one** move:
  - **too damp:** aim warmer if the heater has room; **less** air if it's flat out (the fan was only cooling the box: checked, and undone if it made things damper), except in Drying 1, where the meat is dripping and air comes first; otherwise more air.
  - **too dry:** less air with a **dry cap** (fast, dry air case-hardens), then aim cooler.
- **Designed from data, tested before the box:** batch 1's log, and a model of the box that reproduces batch 1's weight to 4.5 g rms ([details](docs/control-system.md#tested-before-the-box)). Over 10 room/fan cases it reaches 45 % lost **~16 h sooner** than batch 1's firmware. In batch 1's own weather, rebuilt from its log, it would have ended Drying 2 ~10 h sooner.
- **A drying-curve forecast** (`floor + A·e^(−t/τ)`, fitted hourly) gives "done around", and says early when the target is out of reach in this air.
- **Out-of-reach detection:** warnings such as "heater at its limit, air still too cold" are raised with time hysteresis, so a slow batch always has a stated reason.

### Safety engineering

No mains voltage enters the box. The 60 W heater sits behind four independent layers:

| # | Layer | Protects against |
|---|---|---|
| 1 | 10 kΩ pull-down on the MOSFET input | MCU booting, crashed, flashing or unplugged → heater **off** |
| 2 | Interlocks that need **positive proof**: sensor OK, fan measured ≥ 200 rpm, door shut, no fault | No airflow, blind control, door open |
| 3 | 35 °C air ceiling with 2 °C hysteresis → FAULT 3 | Cooking the meat |
| 4 | Task watchdog (5 s) and a 10 A breaker | A frozen loop, a short circuit |

The heater's time limits (v1.0–v1.1) are gone: batch 1 showed them crippling the heating. A bimetal thermal cut-off on the pad plate is planned for box 2.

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

- **[Bill of materials](BOM.md):** every part, where it came from and what it cost.
- **[Wiring schematic and pin map](design/SCHEMATIC.md):** every part, net and pin.
- **[Build guide](design/FINAL_BUILD.md):** the box, step by step, with a full parts list.
- **[Design calculations](design/DESIGN_CALCS.md):** heat balance, airflow, load-cell sizing, safety factors.

---

## Repository

```
firmware/         PlatformIO project: the ESP32 firmware
  src/ include/   one module per part or feature: sensors, fan, heater, scale, batch,
                  climate control, progress, logging, Wi-Fi, notifications, web server
  tools/          Python: log fetch, model fit, PI tuning, test analysis, dashboard mock
design/           schematic, build guide, calculations, drawings
docs/             deep dives and images
marketing/        the Droog product page and brochure
test_logs/        real test data, plots and summaries
BOM.md            bill of materials for box 1: parts, sources, costs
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

## Build it

```bash
git clone https://github.com/M-Attwood/Biltong-Box.git
cd Biltong-Box/firmware
pio run -t upload        # build and flash (PlatformIO)
pio device monitor       # the Serial console: the boot banner lists the keys
```

For Wi-Fi and phone alerts, create `firmware/include/secrets.h` yourself. It's ignored by git; without it the box works offline.

```cpp
#pragma once
#define WIFI_SSID     "your-network"          // 2.4 GHz
#define WIFI_PASSWORD "your-password"
#define NTFY_TOPIC    "a-long-random-topic"   // subscribe to it in the ntfy app
```

## Versions

**`BOX.SOFTWARE.FIX`**: the first number is the physical box, the second a significant software change, the third a bug fix. The running version is in the dashboard footer.

| Version | What |
|---|---|
| **1.0.0** | Box 1, the first real batch |
| **1.1.0** | No fixed fan ceiling, an adaptive humidity controller, the Under the hood page with live settings |
| **1.2.0** | From batch 1: no heater time limits, heat and air decided together, meat taken off handled, the drying-curve forecast, a richer log |
| **2.0.0** | Box 2: planned for later, built on what box 1 taught (below) |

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
