<p align="center">
  <img src="docs/images/banner.png" alt="Droog: a smart biltong box. ESP32, FreeRTOS, C++, closed-loop control, IoT" width="100%">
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

<p align="center">Designed, built and programmed by <b>Michael Attwood</b> · <a href="https://github.com/M-Attwood">@M-Attwood</a></p>

<p align="center">
  <a href="#box-1">The box</a> ·
  <a href="#batch-1-the-first-real-run">Batch 1 results</a> ·
  <a href="#how-it-works">How it works</a> ·
  <a href="#design-process">Design</a> ·
  <a href="#engineering-challenges">Challenges</a> ·
  <a href="#the-dashboard">Dashboard</a> ·
  <a href="#testing">Testing</a> ·
  <a href="BOM.md">Parts and cost</a>
</p>

---

**Biltong** is South African air-dried meat. Making it well comes down to three things: keeping the air at the right temperature and humidity for days, never letting it cook, and knowing when it's done. **Droog** (Afrikaans for "dry") does all three by itself.

You hang the meat, pick wet, medium or dry, and hold the button. The box then:
- **holds the climate** through a three-phase drying recipe, with the heater and fan under closed-loop control;
- **weighs the meat** the whole time, and finishes when it has lost the target share of its weight;
- **messages your phone** along the way;
- **streams everything** to a dashboard on your home Wi-Fi.

> **It works.** Box 1 dried its first real batch: 1.5 kg of meat over 89 hours, with every minute logged. The log showed what held the batch back, and the fixes went into firmware v1.2.0. On a model of the box calibrated on that batch, v1.2 reaches the same dryness about 20 hours sooner.

## What this project shows

| Discipline | What I built |
|---|---|
| **Embedded firmware** | 9,000 lines of ESP32 firmware (C++, and the web pages it serves), in 26 modules: a main loop that never blocks, 3 FreeRTOS tasks, a 10 kHz timer interrupt, a log on flash, settings that survive a restart, a task watchdog |
| **Control engineering** | A PI temperature loop with anti-windup and bumpless switching, a humidity controller that trades heat against airflow, and a drying-curve forecast. Each was tried on a model of the box before the real one |
| **Electronics** | 12 V power distribution, a low-side MOSFET heater drive, a PWM fan with a filtered tachometer, a 24-bit load cell, I²C sensors and a display; the [schematic](design/SCHEMATIC.md) and the [bill of materials](BOM.md) |
| **Safety** | Four independent layers on a 60 W heater, and a box that fails safe when a part or the board fails |
| **Data and modelling** | 4,400 lines of Python: log analysis, curve fitting, PI tuning, design calculations, and a simulator of the box that matches batch 1 to within 0.2 °C |
| **Web and IoT** | A dashboard served by the ESP32 itself, with hand-written SVG charts; a live tuning page; TLS-secured phone alerts |
| **Mechanical design** | Several [design versions](#design-process) on paper, each checked by calculations that re-run from a script: heat balance, airflow, load-cell sizing, structure. A parametric drawing set and 3D renders generated in Python. The drying chamber, the load-cell mount and the airflow path |
| **Product** | A [product page](#the-product-page), a brochure and a brand, which the dashboard's look comes from |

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

- **The chamber:** an 80 L heavy-duty storage box stood on its end, with its lid as the door. The meat hangs from a hook board bolted under a **10 kg load cell**, so only the meat and its hooks are weighed.
- **Heat and air:** two 30 W silicone pads sit low on the side walls, beside the screened air intakes. The 80 mm fan on top pulls the warm air up past the meat and out.
- **The electronics:** an ESP32 on a breadboard on top of the tub, with the six status LEDs and the OLED along the front edge. Box 1 is the working prototype; [box 2](#whats-next) gets a soldered board.
- **The store-bought maker** beside it is a fan, a light and an on/off switch. It measures nothing, so it can't tell when the meat is done.
- **What it cost:** $313 of parts, plus a few I already owned, and about $0.80 of power a batch. Every part, its source and its price are in the [bill of materials](BOM.md).

---

## Batch 1: the first real run

**The run:** 1,545 g of meat on the MEDIUM profile (done at 52 % lost), firmware v1.0.0, 89 hours, logged once a minute (5,361 rows). The recipe holds 23 °C for 12 h (Drying 1), then 27.5 °C (Drying 2), then 25 °C (Finishing).

<p align="center"><img src="test_logs/batch_0005_analysis.png" alt="Batch 1 over 89 hours: meat weight with the drying fit and the target, air temperature, heater, humidity against its band, fan, and drying rate" width="85%"></p>

**What the log showed:**
1. **The room air was too damp for the target.** The humidity never reached its band, and the fan sat at its ceiling 96–98 % of the time. A water budget explains it: heating the incoming room air to 27.5 °C only brings it down to about 57 % RH, and 45 % would need about 31 °C. A drying-curve fit (`W = 783 g + A·e^(−t/35 h)`, within ±3.3 g) showed the meat levelling off at about 48–51 % lost, so the 52 % target was at the edge.
2. **The heater's time limits starved it.** The PI loop held 27.4 ± 0.2 °C for the first 15 h of Drying 2. After that the limits held the heater at 60 %, and the air sat 1–2.5 °C under its setpoint for 37 % of the batch.
3. **Taking a strip off ended the batch early.** A 152 g step at 88.7 h made the weighing untrustworthy, the box fell back on its timed rule, and it said DONE with the meat still hanging at about 45–46 % lost.
4. **The scale held up:** within ±3.3 g of the curve for 89 hours, with 13.7 g of zero drift from the mount creeping.
5. **A second look corrected the first.** The first analysis said 52 % was out of reach. Refitting the curve over sliding windows showed the limit moving between about 47.5 % and 51 % as the room changed, so 52 % was at the edge rather than impossible. The [findings](test_logs/batch_0005_findings.md) keep both, with the correction.

**What changed, in v1.2.0:**
- the heater's time limits are gone (the four safety layers stay);
- heat and airflow are decided together ([below](#the-control-system));
- a strip taken off rescales the start weight, instead of counting as drying;
- a drying-curve forecast says when the batch will be done, and warns early when the target is out of reach in this air;
- the log adds the clock time, the setpoint, the fan's rpm and the forecast.

**Tested on a model before the box.** The model rebuilds batch 1's own weather from its log, then matches the real batch to within 0.2 °C, 0.6 % RH and 0.3 points of weight lost. In that same weather, v1.2 ends Drying 2 at about 60 h instead of 71 h, and reaches 45 % lost at about 75 h instead of 95 h ([replay chart](docs/control-system.md#batch-1-again-with-v12)).

**The data:** [the full log (CSV)](test_logs/batch_0005.csv) · [the per-phase summary](test_logs/batch_0005_summary.txt) · [all the findings](test_logs/batch_0005_findings.md) · [a guide to the logs](test_logs/README.md). The chart and the summary come from [`analyse_batch.py`](firmware/tools/analyse_batch.py).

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

No mains voltage enters the box: the only mains part is the 12 V supply. The box draws about 6 A at most.

| Part | Role |
|---|---|
| DFRobot **FireBeetle 2 ESP32-E** (16 MB flash, 2 MB PSRAM) | the controller |
| **SHT41** (I²C) | air temperature and humidity, CRC-checked |
| **10 kg bar load cell + HX710C** 24-bit ADC | weighs the hanging meat |
| **2 × 30 W silicone heater pads** on a MOSFET module | 60 W of heat, time-proportioned |
| **Foxconn PVA080G12Q** 80 mm 4-wire PWM fan | airflow, with its speed measured |
| 12 V 10 A supply, 10 A resettable breaker, 5 V buck | power |
| 0.91″ OLED, 6 status LEDs, a button, a door reed switch | the box's own interface |
| 80 L heavy-duty storage box, a hook board and a drip tray | the drying chamber |

<p align="center"><img src="design/SCHEMATIC.svg" alt="Wiring schematic: power and heater, MCU and peripherals" width="100%"></p>

- **[Bill of materials](BOM.md):** every part, where it came from and what it cost.
- **[Wiring schematic and pin map](design/SCHEMATIC.md):** every part, net and pin.
- **[Hardware notes](docs/hardware.md):** the details that mattered, and box 1's known limits.
- **[Build plan](design/FINAL_BUILD.md)** and **[design calculations](design/DESIGN_CALCS.md):** written before the build: heat balance, airflow, load-cell sizing, safety factors. The BOM lists what changed during the build.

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

- **One loop, never blocked:** `loop()` owns all the hardware and state. Every module is a small state machine scheduled on `millis()`.
- **Slow work runs elsewhere:** anything that can take seconds (a TLS handshake, streaming a 300 KB log) runs in a FreeRTOS task on the other core.
- **Tasks share nothing directly:** they talk to the loop only through a **mutex-guarded snapshot** (reading) and **queues** (writing), so the web page can never catch the firmware half-way through a change.
- **Every batch is a data set:** a row a minute goes to the box's own flash, and the last 30 batches are kept, each downloadable as a CSV.

More in [firmware architecture](docs/architecture.md).

### The control system

<p align="center"><img src="docs/images/control-loops.png" alt="The control system: a PI temperature loop through the interlocks to the heater, and a humidity controller that moves the fan and the setpoint together" width="100%"></p>

**Temperature: a PI loop.**
- Its starting gains come from a physics model of the tub with lambda tuning: 60 W lifts it about 4.5 °C, with a 15-minute time constant. The on-box tune test will refine them from a measured step response.
- It runs every 10 s on a 10 s average, and drives the heater through a 2-second time-proportioning window.
- Anti-windup, and bumpless switching between AUTO and MANUAL and when it's retuned live.

**Humidity: decided together with heat.** Warm air holds more water, but more air also carries the heat away, so heat and air can't be tuned on their own. Every 2 minutes the controller makes one move:

| The air is | It tries, in order |
|---|---|
| **too damp** | 1. aim up to 2 °C warmer, while the heater has room<br>2. if the heater is flat out, **less** air: the extra air was only cooling the box. The move is checked after a wait, and undone if the box got damper<br>3. otherwise more air, in steps that double while the humidity keeps climbing. In Drying 1 the dripping meat is the damp, so air comes first |
| **too dry** | 1. take back any warm shift<br>2. less air, down to a dry cap: fast, dry air case-hardens the meat<br>3. aim up to 2 °C cooler |

**Chosen on a model, not by guesswork.** The box simulator (`climate_sim.py`) runs whole batches in 5 rooms with 2 fans. Averaged over those 10 cases, the hours to reach 45 % lost:

| Controller | Hours to 45 % lost |
|---|---|
| v1.0 (batch 1's firmware) | 111.7 |
| v1.0 without the heater time limits | 103.1 |
| **v1.2** | **95.8** |

- **A rejected alternative:** a trial-and-error ("perturb and observe") fan controller did no better on average, and was worse in batch 1's room.
- **Robust:** halving or doubling the uncertain physics (water buffering, heavy parts, pad lag) barely changes the results, and nothing oscillates.

**"Done" and the forecast.** The firmware fits the drying curve (`floor + A·e^(−t/τ)`) every hour. That gives the dashboard's "done around", and an early warning when the target is below where the curve levels off. Warnings such as "heater at its limit, air still too cold" are raised with time hysteresis, so a slow batch always has a stated reason.

More in [control system](docs/control-system.md).

### Safety

The 60 W heater sits behind four independent layers:

| # | Layer | Protects against |
|---|---|---|
| 1 | 10 kΩ pull-down on the MOSFET input | MCU booting, crashed, flashing or unplugged → heater **off** |
| 2 | Interlocks that need **positive proof**: sensor OK, fan measured ≥ 200 rpm, door shut, no fault | No airflow, blind control, door open |
| 3 | 35 °C air ceiling with 2 °C hysteresis → FAULT 3 | Cooking the meat |
| 4 | Task watchdog (5 s) and a 10 A breaker | A frozen loop, a short circuit |

When the hardware fails, it fails safe:
- **The board crashes:** the heater goes **off** and the fan goes to **full speed**, using the fan's own pull-up. Both are deliberate.
- **The sensor is missing, or the fan stalls:** a coded fault on the LEDs, a phone alert and a dashboard banner. The box recovers by itself once the part is back.

A bimetal thermal cut-off on the heater is planned for box 2.

---

## Design process

Box 1 was designed on paper first, through several versions. Every number came from calculations that re-run from a script.

| Version | The design | Outcome |
|---|---|---|
| v2 | A garage or porch box: an 86 W heater, an S-type load cell, small 105 g strips | Replaced the same day by v3, for indoors only |
| v3 | A plywood and foam box with a front door: a 38 W heater, one bar load cell under the roof, 12 hooks | Fully calculated, then dropped: too much fabrication |
| v4 | A storage tub built from shop-bought and kitchen parts | Refined into v5 |
| **v5** | A storage tub stood on its end: a pine hook board on one load cell, the heater low down, the fan on top | **Chosen, and built as box 1**, with the changes listed in the [BOM](BOM.md#5-planned-then-changed-during-the-build) |
| v6 | A parametric pine box, drawn by a Python script | Drawn in full, not built |

<p align="center">
  <img src="design/final_front.svg" alt="v5 layout, front view: the fan and electronics on top, the hook board under the load cell, the meat, the heater low down, an intake in each side, the drip tray" width="48%">
  <img src="design/final_side.svg" alt="v5 layout, side section: the door on the left, the air rising past the meat to the fan" width="48%">
  <br>
  <sub>v5, the layout box 1 is built on: green is weighed, red is heat, blue is air. It was drawn before the build, so it shows the planned resistor heater and 20 kg cell; box 1 has two silicone pads and a 10 kg cell.</sub>
</p>

**The calculations** ([`final_calcs.py`](design/final_calcs.py), [design calculations](design/DESIGN_CALCS.md)). Each assumption is a named constant, so changing one re-runs every number, and re-running them today reproduces the saved results exactly. These were worked out for the 100 L tub the plan named:
- **A market survey first:** domestic biltong boxes run about 40 W indoors, with no temperature control and no scale. Droog stays in that power class, and adds closed-loop control and weighing to a target.
- **Heat balance:** the tub loses 6.7 W per °C of difference with the room. That sets how far the heater can lift the air, worked out for five rooms from winter to summer. With the 60 W pads: about +4 to +5 °C in main drying.
- **The worst case:** a heater stuck on, with the code dead and the fan stalled, reaches about 35 °C in a 26 °C room. That spoils a batch but isn't a fire risk, so the bare tub needs no air cut-off. An insulated box would.
- **Airflow:** 15 m³/h is needed through the screened intakes and exhaust, and the planned fan gave 1.7 times that.
- **The scale:** a full rack is 6.8 kg, against the 10 kg cell's 15 kg safe overload (a safety factor of 2.2). The datasheet's worst-case drift led to a temperature calibration that's now in the firmware: −5.1 g/°C, measured on the box.
- **Structure:** the top batten carrying 13.5 kg, twice a full rack, bends 1.2 mm, with a safety factor of 7.

**Parts picked on paper.** Each part was chosen from three or four candidates on price, spec and failure mode ([build plan §5](design/FINAL_BUILD.md#5-electronics-one-job-at-a-time)). For example:
- a common screw-terminal MOSFET module was rejected because it needs 5 V logic, and the ESP32 gives 3.3 V;
- a solid-state relay was rejected as the heater's backup switch, because it fails shorted, just like the MOSFET it would back up.

Ideas that were ruled out are written down with the reason, so they aren't tried twice: four load cells under the box (±6 h on "done"), an insulated cooler (too short inside, and it would need an air cut-off), adjustable buck converters (they need a meter to set).

### v6: a box drawn by a script

<p align="center">
  <img src="design/box/render_open.jpg" alt="v6 render: the pine box with its door open, strips on the hook board, the drip tray and the electronics box on the roof" width="48%">
  <img src="design/box/render_exploded.jpg" alt="v6 exploded render: the panels, roof, hook board, door seal, heater tray and drip tray" width="48%">
</p>

<p align="center"><img src="design/box/BOX-01_assembly.svg" alt="Drawing sheet BOX-01, general arrangement: front view, section A-A, top view and a numbered parts list" width="100%"></p>

The v6 wooden box lives in one 1,200-line Python script, [`box_drawings.py`](design/box/box_drawings.py). Every dimension is a named constant: change one, re-run, and it writes:
- **four A3 drawing sheets:** [general arrangement](design/box/BOX-01_assembly.svg), [parts and cut list](design/box/BOX-02_parts_cutlist.svg), [details](design/box/BOX-03_details.svg), and [electronics and wiring](design/box/BOX-04_electronics_wiring.svg);
- **a 3D render page** ([`render.html`](design/box/render.html)), where the renders above come from;
- **a checks report** ([`box_checks.txt`](design/box/box_checks.txt)): every clearance against its minimum, the heat and airflow results, the load cell's safety factor, the wire lengths to cut, and a scan of the drawings for overlapping text.

Re-running it reproduces the committed drawings exactly. More in the [design folder's guide](design/README.md).

---

## Engineering challenges

<details>
<summary><b>A tachometer that read 15,000 rpm</b>: a missing ground and motor noise, fixed in hardware and in an interrupt</summary>

- **The problem:** the PWM fan's motor driver puts ~20 kHz noise on its open-collector tach line, and the first readings were nonsense.
- **The fix, in three steps:**
  1. Found a **missing shared ground** between the logic and 12 V sides.
  2. Added a **4.7 kΩ / 100 nF RC filter**.
  3. Replaced edge interrupts with a **10 kHz hardware-timer ISR** that reads the GPIO input register directly, and only accepts a level after 4 equal samples (0.4 ms).
- **The result:** readings track the fan's datasheet curve. A stall is flagged after 5 s below 200 rpm.
</details>

<details>
<summary><b>Weighing you can trust for 4 days</b>: a 24-bit load cell with drift, jump and temperature correction</summary>

- **The hardware:** a 10 kg bar cell read by a 24-bit HX710C.
  - The ADC is **bit-banged inside a critical section**: holding its clock high for more than 60 µs powers the chip down.
  - The 24-bit result needs **two's-complement sign extension**.
  - A **stuck-data-line check** catches a dead or shorted amplifier that would otherwise read a perfect, wrong zero.
- **Making it reliable over days:**
  - minute medians, a drift clamp, and **jump detection** (a strip falling off)
  - **temperature compensation**: −5.1 g/°C, measured on the real box
  - an integrity grade (good / fair / poor) that hands over to time-based rules when the weighing can't be trusted
  - a two-press start that waits until the reading is still before taking the zero and the start weight
</details>

<details>
<summary><b>Real-time behaviour on a dual-core MCU</b>: TLS and web traffic that never stall the drying</summary>

- **The rule:** nothing in `loop()` blocks.
- **TLS on core 0:** notifications run in a task at **priority 0**, the same as the idle task. The crypto maths (~1 s) shares the core instead of starving the idle task and tripping the watchdog.
- **The web server** streams log files straight from LittleFS in its own task.
- **Crossing between tasks:** a FreeRTOS mutex guards the readings, and a queue carries commands back to `loop()`.
</details>

<details>
<summary><b>Electronics that fail safe</b>: every loose wire ends in a safe, visible state</summary>

- **Heater:** a 10 kΩ pull-down at the MOSFET module's input means the heater is off whenever the ESP32 isn't driving it: booting, flashing, crashed, or a loose jumper.
- **Scale:** a 10 kΩ pull-up on the amplifier's data line makes an unplugged wire read "never ready", reported as MISSING, instead of random numbers.
- **Fan:** its PWM input idles at 4.5 V, above the ESP32's 3.6 V maximum, so the pin is driven push-pull at 3.3 V and never left open-drain.
</details>

<details>
<summary><b>Secure, private IoT</b>: pinned TLS, and secrets that never reach git</summary>

- **Pinned TLS:** notifications go over TLS to the **ISRG roots**, verified against ntfy.sh's live certificate chain. Nobody on the network can impersonate the server.
- **Secrets stay local:** Wi-Fi credentials and the notification topic live in an untracked header and never touch the repository.
- **Never blocks the box:** Wi-Fi reconnects with exponential back-off, and the box dries exactly the same with or without a network.
</details>

<details>
<summary><b>Data-driven tuning</b>: test programs on the box, analysis on the PC</summary>

- **Test programs on the box itself:** a heat ramp, a 30-minute quick test, a 3-hour step-response tune and a closed-loop check. Each one logs to flash.
- **Python tools** pull the log over USB and fit a first-order-plus-dead-time model of the box. They then recommend PI gains (lambda tuning), and score a check run as *good*, *too slow* or *too twitchy*. On fake test data, the fit recovers the heat lift to within 1–2 %.
- **A mock server** (`firmware/tools/dashboard_mock.py`) serves both web pages with realistic fake data, so the UI is built and tested on a PC.
</details>

---

## The dashboard

The box serves its own dashboard at `http://biltong.local`. The browser does all the drawing, so the ESP32 stays free for drying.

<p align="center">
  <img src="docs/images/dashboard-hero.png" alt="Dashboard: phase headline and the live front panel" width="76%">
  &nbsp;
  <img src="docs/images/dashboard-phone-dark.jpg" alt="Dashboard on a phone, dark mode" width="21%">
</p>

<p align="center">
  <img src="docs/images/dashboard-progress.png" alt="Progress chart: weight lost, phase bands, target and forecast" width="100%">
</p>

- **Live front panel:** the box's six status LEDs, mirrored by the same rules as the hardware.
- **Progress and climate charts:** weight lost against the target with the forecast, the temperature against its setpoint, the humidity against its band, and what the heater and fan did about it.
- **Built-in charting:** SVG drawn by ~80 lines of hand-written JavaScript, so the page needs no library and no internet.

### Under the hood: `/hood`

A second page shows every number the firmware is working with, and lets you drive and tune the box live.

<p align="center">
  <img src="docs/images/hood-live.png" alt="Under the hood: live internals of every subsystem" width="76%">
  &nbsp;
  <img src="docs/images/hood-phone-dark.jpg" alt="Manual controls on a phone" width="21%">
</p>

- **Controls:** AUTO / MANUAL, heater and fan sliders, and the door switch.
- **Live internals:** the PI terms, the climate controller's last decision and why, the drying-curve forecast, the scale's raw counts and integrity grade, and the system's memory, Wi-Fi and storage.
- **24 tunable settings,** range-checked on the device, saved to flash and logged when changed. The recipe, PI gains and climate controller can all be adjusted; the safety layers can't.

More in [dashboard](docs/dashboard.md).

### The product page

<p align="center">
  <img src="docs/images/marketing-page.png" alt="The Droog product page" width="80%">
</p>

The dashboard's look comes from Droog's [product page](marketing/droog.html) and [brochure](marketing/Droog-Biltong-Box.pdf).

---

## Testing

Each part is tested on the bench first, then in a real batch. [`LATER.md`](LATER.md) is the engineering log: each open test with what's known and the exact steps.

<p align="center"><img src="test_logs/quick_2026-11-20_quick.png" alt="Quick test: base, heat step, PI hold and cool-down" width="80%"></p>

**Quick test, 20 Nov 2026** ([summary](test_logs/quick_2026-11-20_summary.txt)): the heater, the PI hold, the logging and the log fetch all passed. The PI loop held within 0.2 °C of a 27.16 °C setpoint, and the scale's noise was ±0.1 g between rows.

✅ = done on the real hardware or tooling · ⏳ = still to do (the steps are in LATER.md)

| Area | Test | Status |
|---|---|---|
| **Batch 1** | **a full 89 h batch on box 1, logged every minute and analysed** | ✅ |
| Fan | rpm against duty at 20 / 40 / 70 / 100 %, against the datasheet range | ✅ |
| Fan | the tach noise fix: shared ground, RC filter, sampling debounce | ✅ |
| Fan | a stall, by holding the blades | ⏳ |
| Heater | switching, and the pull-down: unplugged means off | ✅ |
| Heater | the interlock: fan at 0 % blocks the heat | ✅ |
| Heater | the over-temperature trip; the door interlock in the tub | ⏳ |
| Scale | raw readings, then calibration with a 1.4 kg known mass | ✅ |
| Scale | noise of ±0.1 g between rows | ✅ |
| Climate control | the quick test: heat step, PI hold, cool-down | ✅ |
| Climate control | the 3 h tune test, then the closed-loop check | ⏳ |
| Model | the box simulator against batch 1: within 0.2 °C, 0.6 % RH and 0.3 points of weight lost | ✅ |
| Tooling | the tuning maths on fake test data | ✅ |
| Connectivity | Wi-Fi, `biltong.local` and the dashboard on the box | ✅ |
| Connectivity | phone alerts on the box | ⏳ |
| Web UI | both pages against the mock: desktop, phone, dark mode, controls, range checks, reset | ✅ |
| Web UI | the Under the hood page on the box | ⏳ |
| v1.2.0 | on the box: a 1 h full-heat check, then batch 2 | ⏳ |
| Firmware | every change builds warning-free before it's committed | ✅ |

More in [testing](docs/testing.md).

---

## What's next

**Versions are `BOX.SOFTWARE.FIX`:** the first number is the physical box, the second a significant software change, the third a bug fix. The running version is in the dashboard's footer.

| Version | What |
|---|---|
| **1.0.0** | Box 1, the first real batch |
| **1.1.0** | No fixed fan ceiling, an adaptive humidity controller, the Under the hood page with live settings |
| **1.2.0** | From batch 1: no heater time limits, heat and air decided together, meat taken off handled, the drying-curve forecast, a richer log |
| **2.0.0** | Box 2: planned for later, built on what box 1 taught |

**Next on box 1:** v1.2.0's first run on the box, then batch 2, and the open tests above.

**What box 2 will improve:**
- **Drainage.** Drying 1 drips a lot, and the puddle keeps the air damp. Box 2 gets a sloped floor or drip funnel into a drain fitting, with a water trap and a catch bottle outside the box.
- **A sturdier scale mount:** a rigid metal mount on a frame instead of a wooden batten in a flexible plastic wall, an overload stop, and the fan on rubber mounts. Less drift and fewer jumps mean the weight-based "done" can be trusted sooner.
- **A hardware thermal cut-off** on the heater, before any insulation goes on.
- **A soldered control board** in an enclosure, in place of the breadboard.

**Software:** starting and stopping a batch from the dashboard, comparing past batches on one chart, a summary message at the end of each batch, and learning phase lengths and the drying curve from past logs. The full list is in the [roadmap](ROADMAP.md), and every change is in the [changelog](CHANGELOG.md).

---

## Repository

```
firmware/         PlatformIO project: the ESP32 firmware
  src/ include/   one module per part or feature: sensors, fan, heater, scale, batch,
                  climate control, progress, logging, Wi-Fi, notifications, web server
  tools/          Python: log fetch, model fit, PI tuning, test and batch analysis,
                  the box simulator, the dashboard mock
design/           the design versions, calculations, drawings and schematic (guide: design/README.md)
docs/             deep dives and images
marketing/        the Droog product page and brochure
test_logs/        real test and batch data, charts and summaries
BOM.md            bill of materials for box 1: parts, sources, costs
PLAN.md           the original plan and drying recipe
LATER.md          the engineering log: every open test and parked issue
ROADMAP.md        what's next
CHANGELOG.md      what changed in each version
LICENSE           GNU GPL v3   ·   LICENSING.md: the dual licence (GPL v3 or commercial)
```

**Deep dives:** [firmware architecture](docs/architecture.md) · [control system](docs/control-system.md) · [testing](docs/testing.md) · [hardware](docs/hardware.md) · [dashboard](docs/dashboard.md)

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

## Licence

Droog is **dual-licensed** ([details](LICENSING.md)):
- **Open source, under the [GNU GPL v3](LICENSE).** Free to use, change and share, but you must credit the author, and any changes or devices you share must come with their full source under the same licence.
- **Commercial licence.** Want to use Droog in a closed-source or commercial product? Contact me through [@M-Attwood](https://github.com/M-Attwood) for a commercial licence.

---

<p align="center">
  Designed, built and programmed by <b>Michael Attwood</b> · <a href="https://github.com/M-Attwood">@M-Attwood</a><br>
  <sub>Copyright © 2026 Michael Attwood · dual-licensed: <a href="LICENSE">GPL v3</a> or <a href="LICENSING.md">commercial</a></sub>
</p>
