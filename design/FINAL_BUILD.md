# Final Build (v5): the smart biltong box

> **2026-11-16: the user chose this storage-tub box** (not the pine box in [BOX_BUILD.md](BOX_BUILD.md)).
>
> **Which doc wins:**
> - **Box:** this file, with three later changes from the build chat:
>   - a base board (about 600 × 450 mm) screwed under the tub's bottom end
>   - 2 toggle latches holding the lid on as the door
>   - the top batten fitted **on edge** (42 mm vertical) for stiffness
> - **Electronics:** [SCHEMATIC.md](SCHEMATIC.md), the "v5 as built" version. It replaces this doc's electronics wherever they differ:
>   - 12 V **10 A** supply via an XT30 with a 10 A resettable breaker
>   - **2 × 30 W pads (60 W, 5 A)** on the HW-517 MOSFET, instead of the 36 W resistor heater and relay
>   - no 70 °C cut-off
>   - **10 kg** load cell, HX710 amp, SHT41, OLED
>
> **Tub checks redone for the 60 W pads** (UA 6.7 W/°C):
> - **Heat lift:** about **+4 to +5 °C** in main drying, instead of the +1.9 °C below.
> - **Stuck-on heater with the fan stalled:** about **35 °C in a 26 °C room** and **39 °C in a 30 °C room**. That would spoil a batch but isn't a fire risk. If the box is ever wrapped or insulated, fit a 40–45 °C normally-closed cut-off first.
> - **10 kg cell:** a full rack is 6.8 kg and its safe overload is 15 kg. **Hang strips without pressing down on the board**; a 20 kg cell is a drop-in swap.

**Date:** 2026-11-09. **Status:** proposed final design. Once you agree, it replaces [SIMPLE_BUILD.md](SIMPLE_BUILD.md) (v4) and the plywood box in [PLAN.md](../PLAN.md) §2.

**What it is:**
- A **100 L storage tub stood on its end**; its clip-on lid is the front door.
- A **pine hook board** with 12 stainless hooks hangs rigidly from **one 20 kg bar load cell**.
- The meat drips into a **foil tray that is not weighed**.
- A **36 W resistor heater** sits on the lower back wall; an **80 mm PWM fan** on top pulls air through.
- Everything runs on **12 V from one RCM-approved 5 A brick** and draws **3.3 A**.

**Where you buy it:**
- Electronics: **Core Electronics**, plus 2 small parts from **Jaycar** and the fan from **Mwave** (neither is stocked at Core).
- Hardware: **Bunnings only**.

**Reproduce the numbers:** `python design/final_calcs.py`. It reuses the v3 physics in `box_calcs.py`; the output is saved in [final_calcs_output.txt](final_calcs_output.txt).

**Jargon used below:**
- **SF (safety factor):** how many times stronger something is than it strictly needs to be.
- **NC (normally closed):** a switch that conducts until it trips.
- **RH:** relative humidity.
- **I/N:** Bunnings item number. **SKU:** a store's product code.
- **Fixed end / free end:** the load cell is screwed to the box at one end (fixed); the weighed rack hangs from the other (free).

---

## 0. What changed vs SIMPLE_BUILD.md (v4)

| Topic | v4 (tub idea) | v5 (this doc) | Why |
|---|---|---|---|
| Tub | "~80 L, at least 60 cm inside" | **All Set 100 L** (750 × 520 × 380 mm outside), $17.90 | The 80 L All Set is only 620 mm long outside. Hook board + hooks + 35 cm strips + tray need about 580 mm inside, so 80 L is too tight |
| Rack | Cake cooling rack P-clipped to the cell | **One 235 × 19 mm pine board** bolted to the cell, with **12 screw-in 316 stainless hooks** | A cake rack held at one point bends its thin wires (about 130–210 MPa in the wires next to the clip). Its S-hooks would also need a second store. The board is one rigid piece with fixed hook positions, so nothing can tip or slide |
| Heater | Marketplace "12 V 40 W" silicone pad | **4 × 1 Ω 50 W aluminium resistors in series** (36 W, 3.0 A), each on its own 3 mm aluminium plate, all from Core | Exact power with no multimeter (12² ÷ 4 Ω = 36 W). The only branded 12 V pad found (RS PRO 30 W) costs $171.70 |
| Heater cut-off | KSD301 70 °C in series with the heater | Jaycar 70 °C NC switch that powers a **relay coil**. The **relay contact** switches the heater | These bimetal switches are rated only **100 mA at 32 V DC** (10 A is their *AC* rating). Through the relay they carry 76 mA |
| Fuse | Inline blade fuse | **5 A resettable panel circuit breaker** (Core) | Core has no 5 A blade fuse. The breaker resets with a button and needs no spares |
| Fly screens | Magnetic fan filters | **Adhesive fly-screen patches**, outside. The fan clamps the exhaust one | Magnets don't stick to a plastic tub |
| Holes | 80 mm hole saw | **72 mm**, from a $8.98 downlight hole-saw set | Much cheaper. The fan still moves 1.7× the air needed |
| Load-cell amplifier | HX711 | **Makerverse amplifier (HX710 chip)**, $3.05 | It works with HX711 code (gain 128, 10 samples/s) |
| Load-cell drift | DESIGN_CALCS assumed 10 g per 10 °C | Core's datasheet allows **up to 40 g per 10 °C**. Added a **one-off temperature calibration** in step 11 | Keeps "done" at ±0.2 points, even if your cell is a worst-case one (§4) |
| Unchanged | | Pin map, accuracy rules, 12 V only, 5 A brick, no air cut-off needed (bare tub) | |

---

## 1. The accuracy rules, and how this build keeps them

| Rule | How |
|---|---|
| One 20 kg single-point bar cell + amplifier weighs **only rack + meat** | The hook board hangs from the cell's free end. Nothing else touches the board, hooks or meat: there is at least 55 mm of air on every side |
| The rack is held **rigidly**, never swinging | The board is bolted to the cell with 2 bolts and a spacer nut stack. It can't tip, and the hooks are screwed in, so they can't slide |
| Drips fall into a tray that is **not weighed** | The foil tray sits on the tub floor, centred under the strips, with 13–29 mm to spare around the drip zone |
| SHT31 measures the air near the exhaust | The probe hangs about 3 cm under the top wall, beside the fan hole |
| "Done" to about ±0.2 points / ±40 min | The same cell and the same ratio method. Plus the drift check and calibration in §4 |

---

## 2. The box: candidates and pick

| Candidate | Price | Inside height when stood on end | Verdict |
|---|---|---|---|
| **All Set 100 L Heavy Duty, flat lid** (I/N 0406871) | **$17.90** | about 690 mm (750 outside) | ✔ **Pick.** It's the cheapest option that fits. Opaque, heavy-duty walls, and the clip lid works as a door |
| Ezy Storage 92 L Classic, navy (I/N 0431550) | $29.50 | about 630 mm (680 outside) | It fits, but costs $11.60 more for nothing extra |
| All Set 80 L Heavy Duty (I/N 0201356) | $15.90 | about 570 mm (620 outside) | ✘ Too short for 35 cm strips |
| Marquee 60 L insulated cooler (I/N 0637685) | $89.00 | under 560 mm | ✘ Too short. Insulation would also need an extra air cut-off (§3, "Stuck-on heater") |
| Plywood + foam box (v3) | about $150 | 680 mm | ✘ You rejected it: too much fabrication |

**Why a bare plastic tub is good enough:**
- It barely holds heat: 6.7 W lost per °C of difference between box and room.
- So the heater only lifts the box **2–3 °C above the room**, and drying is slower in winter.
- You said slower is fine. The scale still stops at the right weight.
- **The same weakness makes it safe.** Even with the heater stuck on and the code dead, the air can't get much above room + 5 °C (§3). So no box-air cut-off is needed.

---

## 3. Layout

### Front view (lid off)
![Front view](final_front.svg)

### Side section (door on the left)
![Side section](final_side.svg)

### Where everything goes

| Part | Where | Notes |
|---|---|---|
| **Fan** (Arctic P8 PWM PST) | On top, outside, over a 72 mm hole at the **back**. The hole's centre is about 55 mm from the back wall | Blows **up and out**. A fly-screen patch is clamped under it |
| **Electronics box** (UB2) | On top, on the flattest area **in front of the fan**. Keep it off the moulded handle | LEDs and button on its front face. 3 cable glands go through its base *and* the tub top |
| **Top batten** (42 × 19 pine, laid flat) | Across the inside, about 5 mm under the top wall | Its centre line sits **55 mm behind** the box's front–back centre. It's held by 2 screws through each side wall into its end grain |
| **Load cell** | Under the batten, running **front to back** | Fixed end (the end the wires come out of) under the batten. Free end over the box centre. The arrow on the cell points down |
| **Hook board** (340 × 235 × 19 pine) | Bolted under the cell's free end, centred in the box | At least 55 mm of air to every wall |
| **Hooks** (12 × 316 stainless) | Screwed into the board's underside: **4 across × 3 deep**, 80 mm apart left–right and 90 mm apart front–back | Turn each hook so its opening faces the front or back. The strips then hang face-to-face with **65 mm air gaps** |
| **SHT31 probe** | Hanging about 30 mm under the top wall, beside the fan hole | Held by a cable tie through two small holes. Its cable goes up through a base gland |
| **Heater** | 4 plates in a 2 × 2 block on a 400 × 235 pine backboard. The board is bolted to the **lower back wall**, its bottom edge **70 mm above the floor** | It sits below and behind the meat, with 25 mm from the back row of strips. Hang any 35 cm strips in the **front** row |
| **70 °C cut-off** | Bolted to the outer corner of a lower heater plate | Its 2 thin wires run up beside the heater pair |
| **Intakes** | One 72 mm hole in **each side wall**. The centre is about 100 mm above the floor and about 95 mm in front of the back wall | Fly-screen patch on the **outside**, so the inflow presses it against the wall. Air enters right beside the heater |
| **Drip tray** (foil, 325 × 262 mm) | On the floor, centred under the strips | Swap it for a fresh one each batch (pack of 20) |
| **Door switch** | Reed switch on the tub rim at the top-front corner. Magnet on the lid, opposite it | Stuck on with mounting strips. Its cable runs up the outside to a side gland |

### Heights (from the inside of the top wall, downwards)
Your tub's inside height may differ by ±20 mm. **Measure it before cutting anything.**

The spacer nuts are 3 mm on an M4 end and 8 mm on an M5 end, so some rows give a range.

| mm from top | What |
|---|---|
| 5–24 | Top batten |
| 24–45 | Spacer nut + load cell (12.7 mm bar) |
| 28–53 | Spacer nut(s) under the free end |
| about 45–72 | Hook board (19 mm) |
| about 70–120 | Hooks |
| about 105–475 | Meat (35 cm strips, plus about 5 % stretch) |
| about 385–620 | Heater block on the back wall (70–305 mm above the floor) |
| 627–690 | Drip tray on the floor |

### Airflow
1. Room air comes in through the two side holes, right beside the heater.
2. It warms on the plates, rises up the back and through the 65 mm gaps between the strips.
3. It flows round the edges of the hook board and out through the fan on top.
4. The fan works *with* rising warm air (the chimney effect), as in v3.

---

## 4. Check numbers
These come from `python design/final_calcs.py` (full output in [final_calcs_output.txt](final_calcs_output.txt)).

| Check | Result | OK? |
|---|---|---|
| **Box heat loss (UA)** | 6.7 W per °C | Bare tub, as expected |
| **Heater** | 4 Ω, **36 W, 3.00 A**. That's 9 W per resistor, 18 % of each one's rating | ✔ |
| **Heat lift above the room (heater flat out, supply sagging 5 %)** | Surface-dry phase +1.2 °C, main drying +1.9 °C, finishing +2.7 °C | Slow in winter, as accepted |
| **Box RH at the 10 m³/h fan cap** | 20 °C room: 67 % (surface dry), 59 % (drying), 51 % (finishing). 16 °C room: 76 / 66 / 56 % | Good drying air. Below 80 % except a cold-room surface-dry phase, where the fan can go faster (up to about 26 m³/h) |
| **Stuck-on heater, code dead, 26 °C room** | **31 °C** with the fan stalled, 28 °C with it running. In a 30 °C room: 35 °C | ✔ No air cut-off needed. Never past the 35 °C ceiling |
| **Heater plate temperature at full power** | About 47 °C in a 20 °C box, **55 °C in a 28 °C box**. Resistor bodies about 4 °C hotter | ✔ The 70 °C cut-off (trips at 65–75 °C) only opens if the heater is covered |
| **Fan airflow vs need** | **26 m³/h** through two 72 mm screened intakes and a 72 mm screened exhaust, against 15 m³/h needed (10 m³/h × SF 1.5) | ✔ 1.7× |
| **Load-cell overload** | Rack 1.05 kg + 12 big 480 g strips = 6.8 kg. ×2 for hands while hanging strips = 13.5 kg. Safe overload is 30 kg | ✔ **SF 2.2** |
| **Load-cell drift (5 °C swing)** | Worst case on Core's datasheet: 20 g = ±0.8 points (±2.5 h). DESIGN_CALCS value: 5 g = ±0.2 points (±38 min). **Worst case after the step-11 calibration: 5 g = ±0.2 points** | ✔ With the calibration |
| **Rack clearances** | Board to the walls: 55 mm. Strips to the side walls: 75 mm. Strips to the door: 70 mm. Strips to the hot resistors: 25 mm. Strips: 20 mm apart edge to edge, 65 mm face to face | ✔ |
| **Tray coverage** | It catches the whole strip footprint (300 × 205 mm), with 13 mm to spare left/right and 29 mm front/back | ✔ |
| **Top batten** (42 × 19, 450 mm span, 13.5 kg in the middle) | Bends 1.2 mm, 5.9 MPa | ✔ SF 7 |
| **Hook board** (hung from its centre, 2× load) | 0.32 MPa | ✔ SF > 100 |
| **Power** | Heater 3.00 + fan 0.08 + logic 0.15 + relay 0.04 = **3.27 A**. That's 65 % of the brick and 65 % of the breaker | ✔ Within the 3.4 A budget |
| **MOSFET** | 0.05 W lost. No heatsink needed | ✔ |
| **Relay** | Contacts carry 3 A of their 10 A (28 V DC) rating. The cut-off carries 76 mA of its 100 mA DC rating | ✔ |

**The drift finding, in plain words:**
- A load cell's zero (its reading with no load) creeps a little as its temperature changes.
- Core's datasheet allows up to **0.2 % of full scale per 10 °C**, which is 40 g per 10 °C for this cell. DESIGN_CALCS had assumed a quarter of that.
- Most cells are much better than their worst-case spec, but you can't know yours until you test it.
- **The fix costs nothing:**
  - In step 4, log the empty rack overnight while the room warms and cools.
  - The slope you see (grams per °C) becomes one number in the firmware, which subtracts it.
  - That brings even a worst-case cell back to ±0.2 points.
- This is a firmware task for step 4 / 11. No firmware has been changed.

---

## 5. Electronics: one job at a time

**All prices are AUD including GST, checked on each store's product page on 2026-11-09.**
- **Stock:** "in stock" means in stock online that day. "Back-order" means "Available with a lead time" on Core's site.
- **Jargon:**
  - **Logic level** = the voltage the ESP32's pins put out (3.3 V).
  - A MOSFET is "fully on" when its resistance is tiny at that gate voltage.

### 5.1 Load cell
| Candidate | Price | For | Against |
|---|---|---|---|
| **Core 20 kg Beam Load Cell** (CE08687) ✔ | $6.55 | Single-point bar. SF 2.2. M4 and M5 holes | **Back-order** (no dispatch date shown). Zero drift up to 0.2 % FS/10 °C (see §4) |
| Core 10 kg Beam Load Cell (CE08686) | $5.85, in stock | Half the drift in grams | SF only 1.1: one heavy hand while hanging strips can overload it |
| SparkFun 10 kg bar with hook | $43.45 | | It hangs from a hook, which is the swinging rack the rules forbid. Also 10 kg |

**Pick:** [20kg Beam Load Cell, CE08687](https://core-electronics.com.au/makerverse-20kg-load-cell.html), **$6.55, back-order**. Order it first. If Core's lead time is long, any "20 kg single-point aluminium bar cell, 80 × 12.7 × 12.7 mm" with M4/M5 holes is a direct swap.

### 5.2 Load-cell amplifier
| Candidate | Price | For | Against |
|---|---|---|---|
| **Makerverse Load Cell Amplifier** (CE08248) ✔ | **$3.05** (sale, shelf stock only; normally $4.35), in stock | Runs at 2.6–5.5 V. 18 effective bits. 10 or 40 samples/s | It uses the HX710 chip, a close cousin of the HX711. HX711 code works at gain 128 (the default) |
| SparkFun HX711 (SEN-13879) | $19.05, in stock | Real HX711. Separate analog supply | 6× the price. Noise isn't the limit here; drift is |
| Adafruit HX711 (ADA5974) | $17.40, in stock | Real HX711 | Same |

**Pick:** [Makerverse Load Cell Amplifier, CE08248](https://core-electronics.com.au/makerverse-load-cell-amplifier.html), **$3.05, in stock**. Wiring is unchanged: clock to GPIO 19, data to GPIO 34, power from 3.3 V.

### 5.3 Temperature and humidity sensor
| Candidate | Price | For | Against |
|---|---|---|---|
| **DFRobot SHT31 Weather-proof** (SEN0385) ✔ | $33.06, in stock | Sealed probe on a 1 m cable. ±2 %RH, ±0.2 °C. Works with the existing `sht31.h` code | Costs more than a bare board |
| DFRobot Gravity SHT31-F (SEN0334) | $16.17, in stock | Same chip, with a waterproof PTFE filter on the sensor | Its circuit board would sit unprotected in humid, salty air inside the box |
| Adafruit SHT41 (ADA5776) | $10.50, in stock | Cheapest, accurate | Different chip family: needs a new driver |

**Pick:** [SHT31 Weather-proof Temperature & Humidity Sensor, SEN0385](https://core-electronics.com.au/sht31-weather-proof-temperature-humidity-sensor.html), **$33.06, in stock**. It replaces the DHT11 on SDA/SCL (GPIO 21/22).

### 5.4 Fan (80 mm, 4-pin PWM with speed signal)
**Core doesn't stock any 12 V 80 mm PWM fan** (only 5 V USB fans), so the best alternative store is a PC shop. Mwave was checked.

| Candidate | Price | For | Against |
|---|---|---|---|
| **Arctic P8 PWM PST** (Mwave AC40981) ✔ | $12.00, in stock | The fan planned since v3. 4-pin PWM + speed signal. Quiet | — |
| Arctic P8 Max (Mwave AC91065) | $10.00, in stock | More pressure | Up to 5000 rpm, so loud. The extra pressure isn't needed |
| Adafruit 5 V USB fan 8 cm (Core ADA6102) | $22.50, in stock | From Core | No PWM input and no speed signal, so stall detection is impossible |

**Pick:** [ARCTIC P8 PWM PST 80mm (Mwave AC40981, model ACFAN00150A)](https://www.mwave.com.au/products/arctic-p8-pwm-pst-80mm-black-fan-singlepack-ac40981), **$12.00, in stock**, plus delivery.

### 5.5 Heater
| Candidate | Price | For | Against |
|---|---|---|---|
| **4 × Core 1 Ω 50 W aluminium resistors in series**, each bolted to a **Makera 100 × 150 × 3 mm aluminium plate** ✔ | 4 × $8.65 + 4 × $10.50 = **$76.60**, in stock | Power is exact (36 W) with no multimeter. Resistors run at 18 % of rating. No cutting. All from Core | 8 bolts and 3 soldered links |
| RS PRO 12 V 30 W silicone mat, 150 × 200 mm (RS 731-366) | **$171.70** | Branded, specified, peel-and-stick | Far too expensive |
| Marketplace "12 V 40 W" silicone pad | about $12 | Simplest to fit | Wattage claims are unreliable and you can't check them without a meter. Overseas shipping |

**Pick:**
- 4 × [Power Resistor 1 Ohm 50W, CE05298](https://core-electronics.com.au/power-resistor-1-ohm-50w.html), $8.65 each, in stock.
- 4 × [Aluminium Plate 3 × 100 × 150 mm, CE10612](https://core-electronics.com.au/aluminum-6061-plate-3mm-100mm-150mm.html), $10.50 each, in stock.
- Optional: [1.0 g thermal paste, AH1619B](https://core-electronics.com.au/10g-silver-cpu-heatsink-thermal-paste-syringe.html), $6.10, in stock.

### 5.6 Heater switch (MOSFET module)
| Candidate | Price | For | Against |
|---|---|---|---|
| **Core MOSFET Power Switch Module** (CE09733) ✔ | $1.35, in stock | **2 × AOD4184** (the type the plan asked for). 3.3–5 V logic. 10 A, 30 V | Bare pins: solder headers or wires |
| DFRobot Gravity MOSFET Power Controller (DFR0457) | $6.58, in stock | 3.3–10 V logic. 20 A. Screw terminals | 5× the price |
| Adafruit MOSFET Driver (ADA5648) | $7.55, in stock | Plug-in leads | Tiny AO3406, rated 3.6 A *peak*: too close to our 3 A |
| Core MOSFET Module, screw terminals (CE09435) | $1.80 | | 5 V logic only: the IRF520-style trap |

**Pick:** 2 × [MOSFET Power Switch Module, CE09733](https://core-electronics.com.au/mosfet-power-switch-module.html), $1.35, in stock. The second one is a spare. Keep the 10 kΩ pull-down from GPIO 18 to GND.

### 5.7 Hardware safety interlock (relay + 70 °C cut-off)
**Why a relay:**
- Bimetal cut-offs like the KSD301 are rated **10 A only on AC** (Jaycar's listing: "32VDC-100mA, 125VAC-10A").
- On 12 V DC their contacts can't safely break 3 A.
- So the cut-off now feeds the **coil** of a relay (76 mA), and the relay's contacts (10 A at 28 V DC) switch the heater.
- If the cut-off opens, or any wire to it breaks, the relay drops and the heater stops.
- The relay is also a second switch in series with the MOSFET. That matters because MOSFETs fail *shorted*.

| Candidate | Price | For | Against |
|---|---|---|---|
| **Core 5V Single Channel Relay Module 10A** (CE05137) ✔ | $3.95, in stock | 10 A at 28 V DC. Mechanical, so it fails differently from the MOSFET | It clicks (once, at power-up) |
| Pololu relay carrier, 12 V (POLOLU-2482) | $14.70, in stock | Omron relay | 4× the price |
| Pololu isolated solid-state relay, 30 V 11 A (POLOLU-5421) | $7.90, in stock | Silent | Built from MOSFETs, so it fails the same way as the heater MOSFET (shorted) |

| Cut-off candidate | Price | For | Against |
|---|---|---|---|
| **Jaycar 70 °C Thermal Circuit Breaker, NC** (ST3823) ✔ | $6.75, in stock | Trips at 70 ± 5 °C, resets at 58 °C. 10 K above the plate's normal maximum | Core has none |
| Jaycar 60 °C NC (ST3821) | $6.75 | | Only 5 K above a hot day's plate temperature: nuisance trips |
| Jaycar 90 °C NC (ST3825) | $6.75 | | A looser guard for the plastic wall |

**Picks:**
- [5V Single Channel Relay Module 10A, CE05137](https://core-electronics.com.au/5v-single-channel-relay-module-10a.html), $3.95, in stock.
- [Jaycar 70º C Thermal Circuit Breaker, ST3823](https://www.jaycar.com.au/70-c-thermal-circuit-breaker/p/ST3823), $6.75, in stock.

### 5.8 12 V → 5 V buck (powers the FireBeetle and the relay coil)
| Candidate | Price | For | Against |
|---|---|---|---|
| **DFRobot DC-DC Buck Converter 7-24V to 5V 4A** (DFR0831) ✔ | $8.20, in stock | Fixed 5 V. 4 A of headroom | Bigger than needed |
| DFRobot Buck-Mode Module 8–28 V to 5 V 3 A (DFR0571) | $5.99, in stock | Small | Has to be soldered onto a board |
| Pololu D24V7F5, 5 V 600 mA | $7.65, in stock | Tiny, well protected | ESP32 Wi-Fi peaks + relay ≈ 600 mA: no margin |
| Adjustable LM2596 modules | $2.40–2.95 | Cheap | They must be set with a multimeter |

**Pick:** [DC-DC Buck Converter 7-24V to 5V 4A, DFR0831](https://core-electronics.com.au/dc-dc-buck-converter-7-24v-to-5v-4a.html), $8.20, in stock.

### 5.9 Power supply, mains lead and DC socket
| Candidate | Price | For | Against |
|---|---|---|---|
| **Mean Well GST60A12-P1M 12 V 5 A** (CE06417) + **2 m IEC mains lead** (CE05319) ✔ | $46.05 + $10.20 = **$56.25**, both in stock | Branded. Mean Well Australia's SAA certificate lists the GST60A12 with the RCM mark. Short-circuit and overload protection | Desktop brick plus a separate lead, not a wall plug pack |
| Core 12 V 5 A power supply + lead bundle (CE09340) | $53.90, back-order (dispatch 11–16 Nov) | One SKU | Brand not stated, and only a 0.5 m lead |
| Core 12 V 10 A supply | $109.95 | | Twice the cost and not needed |

**Checks on the pick:**
- The GST60A12-**P1M** has a **2.5 mm** barrel plug. Core's only panel jack is 2.1 mm, and it's out of stock.
- So the socket comes from Jaycar: [2.5mm Bulkhead DC Power Connector, PS0524](https://www.jaycar.com.au/2-5mm-bulkhead-male-dc-power-connector/p/PS0524), $2.95, in stock. "Male" in Jaycar's naming means the socket with the pin.
- **Check for the RCM tick** on the brick's label when it arrives.

**Picks:**
- [12V DC 5A Fixed 2.5mm Tip Switching Power Supply, CE06417](https://core-electronics.com.au/12v-5a-switching-power-supply-45158.html), $46.05, in stock.
- [2m IEC C13 10A 3 Pin Mains Lead, CE05319](https://core-electronics.com.au/2m-iec-c13-10a-3-pin-black-appliance-mains-lead.html), $10.20, in stock.

### 5.10 Fuse / breaker
| Candidate | Price | For | Against |
|---|---|---|---|
| **5A Panel Mount Circuit Breaker** (AS5505) ✔ | $10.95, back-order (dispatch 10–16 Nov) | Resettable push-button. 50 V DC rated. Panel mount, 12 mm hole. Never trips at 100 % load; trips in 4–40 s at 200 % | Back-order |
| Standard Duty 30A Blade Fuse Holder (CE07848) + 5 A blade fuse | $4.30, back-order | Cheap | Core only sells **15 A** blade fuses, so the 5 A fuse would need a third trip to Jaycar |

**Pick:** [5A Panel Mount Circuit Breaker, AS5505](https://core-electronics.com.au/5a-panel-mount-circuit-breaker-resettable-fuse.html), $10.95, back-order.

### 5.11 LEDs, resistors, button
| Job | Pick | Price | Stock | Alternative considered |
|---|---|---|---|---|
| 6 LEDs | [5mm LEDs 100pcs pack (red, green, blue, yellow, white), CE05103](https://core-electronics.com.au/5mm-leds-100-pcs-pack-20x-red-green-blue-yellow-white.html). Yellow stands in for amber | $2.80 | In stock | SparkFun Rainbow Pack (COM-12903, $6.75) has orange, but only 2 |
| LED bezels (6) | [LED Holder 5mm Chrome, COM-11147](https://core-electronics.com.au/led-holder-5mm-chrome-finish.html) × 6. 8.7 mm hole | $1.05 each | In stock | Adafruit plastic bevel 5-pack ($1.95, back-order) |
| 330 Ω and 10 kΩ resistors | [600 pack of 1/4 W 1 % resistors, 30 values, CE05092](https://core-electronics.com.au/600-pack-of-1-4-watt-1-resistors-30-values-20-of-each.html) | $2.95 | In stock | Single values cost about the same |
| Button | [16mm Panel Mount Momentary Pushbutton, Black, ADA1505](https://core-electronics.com.au/16mm-panel-mount-momentary-pushbutton-black.html) | $2.10 | In stock | SparkFun panel button ($2.15). Your kit button, if you'd rather use that |

### 5.12 Door switch (reed + magnet)
| Candidate | Price | For | Against |
|---|---|---|---|
| **Core Door Switch Sensor, normally open** (CE09248) ✔ | $2.95, back-order (dispatch 17–23 Nov) | Screw/tape-mount reed + magnet, 280 mm lead | Needs a 10 kΩ pull-up on GPIO 36 (it's in the resistor pack) |
| DFRobot Magnetic Contact Switch (SEN0481) | $6.74, in stock | In stock | More than double the price |
| Your kit's reed module | $0 | Already works (step 3) | Bare board: tape it inside a small bag or heat-shrink against the damp |

**Pick:** [Door Switch Sensor (Normally Open), CE09248](https://core-electronics.com.au/door-switch-sensor.html), $2.95, back-order. Or keep your kit one.

### 5.13 Connectors and wire
| Job | Pick | Qty | Price | Stock |
|---|---|---|---|---|
| 12 V and GND distribution | [WAGO 221-413 lever connector](https://core-electronics.com.au/wago-snap-action-solderless-connection-3-conductor-221-413.html) (WG-221-413) | 4 | $1.40 each | In stock |
| Sealed cable entries | [PG-7 cable gland 5-pack, FIT0728](https://core-electronics.com.au/waterproof-cable-gland-pg-7-size-gray.html) (3–6.5 mm cables) | 1 | $3.69 | In stock |
| Heater wiring (3 A) | [18 AWG silicone wire, 1 m red + 1 m black, FIT0585](https://core-electronics.com.au/high-temperature-resistant-silicone-wire-18awg-0-75mm2-1m-red-black.html). Rated 22 A, heat-proof | 2 | $5.28 each | In stock |
| Signal wiring, cut-off pair, extensions | [22 AWG solid wire, black, ADA290](https://core-electronics.com.au/hook-up-wire-spool-black-25-ft.html) + [red, ADA288](https://core-electronics.com.au/hook-up-wire-spool-red-25-ft.html) | 1 + 1 | $9.60 + $9.20 | In stock |
| Permanent board | [Makerverse Protoboard 63 Row, CE07929](https://core-electronics.com.au/protoboard-63-row.html) (same layout as a breadboard) | 1 | $3.70 | In stock |
| FireBeetle socket | [Female header 1×20, CE07759](https://core-electronics.com.au/0-100-2-54-mm-female-header-1x20-pin-straight.html) | 2 | $0.29 each | In stock |
| Fan / sensor / load-cell plugs | [40-pin male header, PRT-12693](https://core-electronics.com.au/header-40-pin-male-long-centered-pth-0-1.html) | 1 | $2.70 | In stock |
| Optional: fan PWM level shifter | [2N7000 MOSFET, CE07139](https://core-electronics.com.au/n-channel-mosfet-2n7000.html). Only needed if the fan's PWM pin sits above 3.6 V; it inverts the PWM | 1 | $0.82 | In stock |
| Optional: heat-shrink | [Heatshrink Pack, Standard, CE09414](https://core-electronics.com.au/heatshrink-pack-standard.html) | 1 | $15.80 | In stock |

### 5.14 Electronics enclosure
| Candidate | Price | For | Against |
|---|---|---|---|
| **UB2 Grey ABS Jiffy Box, 197 × 112 × 63 mm** (AH0152) ✔ | $10.10, in stock | Room for the board, relay, buck, MOSFET, breaker, DC socket, 4 WAGOs and 5 glands | Grey |
| Jiffy Box Black 158 × 95 × 53 mm (CE00784) | $6.90, in stock | Smaller | The relay, breaker body and WAGOs don't fit comfortably |
| DFRobot clear IP box, 168 × 120 × 55 mm | $18.49, in stock | Gasketed | Clear lid, and nearly twice the price |

**Pick:** [UB2 (197 × 112 × 63 mm) Grey ABS Jiffy Box, AH0152](https://core-electronics.com.au/ub2-197lx112wx63hmm-grey-abs-jiffy-box.html), $10.10, in stock.

---

## 6. Shopping list 1: electronics

### Core Electronics (one order)
Verified 2026-11-09. "BO" = back-order.

| # | Part | SKU | Qty | Each | Line | Stock |
|---|---|---|---|---|---|---|
| 1 | [20kg Beam Load Cell](https://core-electronics.com.au/makerverse-20kg-load-cell.html) | CE08687 | 1 | $6.55 | $6.55 | **BO** |
| 2 | [Makerverse Load Cell Amplifier](https://core-electronics.com.au/makerverse-load-cell-amplifier.html) | CE08248 | 1 | $3.05 | $3.05 | In stock |
| 3 | [SHT31 Weather-proof Temp & Humidity Sensor](https://core-electronics.com.au/sht31-weather-proof-temperature-humidity-sensor.html) | SEN0385 | 1 | $33.06 | $33.06 | In stock |
| 4 | [MOSFET Power Switch Module (2× AOD4184)](https://core-electronics.com.au/mosfet-power-switch-module.html) | CE09733 | 2 | $1.35 | $2.70 | In stock |
| 5 | [5V Single Channel Relay Module 10A](https://core-electronics.com.au/5v-single-channel-relay-module-10a.html) | CE05137 | 1 | $3.95 | $3.95 | In stock |
| 6 | [DC-DC Buck Converter 7-24V to 5V 4A](https://core-electronics.com.au/dc-dc-buck-converter-7-24v-to-5v-4a.html) | DFR0831 | 1 | $8.20 | $8.20 | In stock |
| 7 | [12V 5A Power Supply, Mean Well GST60A12-P1M](https://core-electronics.com.au/12v-5a-switching-power-supply-45158.html) | CE06417 | 1 | $46.05 | $46.05 | In stock |
| 8 | [2m IEC C13 Mains Lead](https://core-electronics.com.au/2m-iec-c13-10a-3-pin-black-appliance-mains-lead.html) | CE05319 | 1 | $10.20 | $10.20 | In stock |
| 9 | [5A Panel Mount Circuit Breaker](https://core-electronics.com.au/5a-panel-mount-circuit-breaker-resettable-fuse.html) | AS5505 | 1 | $10.95 | $10.95 | **BO** (10–16 Nov) |
| 10 | [Power Resistor 1 Ohm 50W](https://core-electronics.com.au/power-resistor-1-ohm-50w.html) | CE05298 | 4 | $8.65 | $34.60 | In stock |
| 11 | [Aluminium Plate 3 × 100 × 150 mm](https://core-electronics.com.au/aluminum-6061-plate-3mm-100mm-150mm.html) | CE10612 | 4 | $10.50 | $42.00 | In stock |
| 12 | [Thermal paste 1.0 g](https://core-electronics.com.au/10g-silver-cpu-heatsink-thermal-paste-syringe.html) *(optional)* | AH1619B | 1 | $6.10 | $6.10 | In stock |
| 13 | [5mm LEDs 100 pack](https://core-electronics.com.au/5mm-leds-100-pcs-pack-20x-red-green-blue-yellow-white.html) *(skip if you have kit LEDs)* | CE05103 | 1 | $2.80 | $2.80 | In stock |
| 14 | [LED Holder 5mm Chrome](https://core-electronics.com.au/led-holder-5mm-chrome-finish.html) | COM-11147 | 6 | $1.05 | $6.30 | In stock |
| 15 | [16mm Panel Momentary Pushbutton](https://core-electronics.com.au/16mm-panel-mount-momentary-pushbutton-black.html) | ADA1505 | 1 | $2.10 | $2.10 | In stock |
| 16 | [600 Pack 1/4 W Resistors](https://core-electronics.com.au/600-pack-of-1-4-watt-1-resistors-30-values-20-of-each.html) | CE05092 | 1 | $2.95 | $2.95 | In stock |
| 17 | [Door Switch Sensor (NO)](https://core-electronics.com.au/door-switch-sensor.html) *(or your kit reed)* | CE09248 | 1 | $2.95 | $2.95 | **BO** (17–23 Nov) |
| 18 | [WAGO 221-413](https://core-electronics.com.au/wago-snap-action-solderless-connection-3-conductor-221-413.html) | WG-221-413 | 4 | $1.40 | $5.60 | In stock |
| 19 | [PG-7 Cable Gland 5-Pack](https://core-electronics.com.au/waterproof-cable-gland-pg-7-size-gray.html) | FIT0728 | 1 | $3.69 | $3.69 | In stock |
| 20 | [18AWG Silicone Wire 1 m Red & Black](https://core-electronics.com.au/high-temperature-resistant-silicone-wire-18awg-0-75mm2-1m-red-black.html) | FIT0585 | 2 | $5.28 | $10.56 | In stock |
| 21 | [22AWG Solid Wire, Black](https://core-electronics.com.au/hook-up-wire-spool-black-25-ft.html) | ADA290 | 1 | $9.60 | $9.60 | In stock |
| 22 | [22AWG Solid Wire, Red](https://core-electronics.com.au/hook-up-wire-spool-red-25-ft.html) | ADA288 | 1 | $9.20 | $9.20 | In stock |
| 23 | [UB2 Grey ABS Jiffy Box](https://core-electronics.com.au/ub2-197lx112wx63hmm-grey-abs-jiffy-box.html) | AH0152 | 1 | $10.10 | $10.10 | In stock |
| 24 | [Makerverse Protoboard 63 Row](https://core-electronics.com.au/protoboard-63-row.html) | CE07929 | 1 | $3.70 | $3.70 | In stock |
| 25 | [Female Header 1×20](https://core-electronics.com.au/0-100-2-54-mm-female-header-1x20-pin-straight.html) | CE07759 | 2 | $0.29 | $0.58 | In stock |
| 26 | [40-pin Male Header](https://core-electronics.com.au/header-40-pin-male-long-centered-pth-0-1.html) | PRT-12693 | 1 | $2.70 | $2.70 | In stock |
| 27 | [2N7000 MOSFET](https://core-electronics.com.au/n-channel-mosfet-2n7000.html) *(optional)* | CE07139 | 1 | $0.82 | $0.82 | In stock |
| 28 | [Heatshrink Pack Standard](https://core-electronics.com.au/heatshrink-pack-standard.html) *(optional)* | CE09414 | 1 | $15.80 | $15.80 | In stock |
| | **Core subtotal** | | | | **$296.86** | + shipping (from $7 standard) |

**Cutting the Core order:**
- Without the optional items (12, 27, 28): **$274.14**.
- Without the parts your kit may already cover (13, 16, 17): **$265.44**.

### Jaycar (two parts Core doesn't stock)
| Part | Cat. No | Qty | Price | Stock |
|---|---|---|---|---|
| [70º C Thermal Circuit Breaker, NC](https://www.jaycar.com.au/70-c-thermal-circuit-breaker/p/ST3823) | ST3823 | 1 | $6.75 | In stock |
| [2.5mm Bulkhead DC Power Connector (panel socket)](https://www.jaycar.com.au/2-5mm-bulkhead-male-dc-power-connector/p/PS0524) | PS0524 | 1 | $2.95 | In stock |
| **Jaycar subtotal** | | | **$9.70** | Click & collect at a store, or delivery |

### Mwave (fan)
| Part | SKU | Qty | Price | Stock |
|---|---|---|---|---|
| [ARCTIC P8 PWM PST 80mm](https://www.mwave.com.au/products/arctic-p8-pwm-pst-80mm-black-fan-singlepack-ac40981) (ACFAN00150A) | AC40981 | 1 | $12.00 | In stock |

**Electronics total: $318.56** (Core $296.86 + Jaycar $9.70 + Mwave $12.00), plus delivery. **Without the optional items: $295.84.**

**You already have:** the FireBeetle 2 ESP32-E, breadboard, jumper wires, the kit button/reed/LEDs, and the DHT11 (kept for bench tests).

---

## 7. Shopping list 2: hardware, all from Bunnings

Online prices checked 2026-11-09. Bunnings stock varies by store, so check your store on each page. The tub page says it isn't available for delivery: buy it in store or use click & collect.

| # | Item | I/N | Qty | Each | Line | Used for |
|---|---|---|---|---|---|---|
| 1 | [All Set 100L Grey And Green Heavy Duty Storage Container With Flat Lid](https://www.bunnings.com.au/all-set-100l-grey-and-green-heavy-duty-storage-container-with-flat-lid_p0406871) | 0406871 | 1 | $17.90 | $17.90 | The box (stood on end; lid = door) |
| 2 | [235 x 19mm 1.2m DAR Pine Premium](https://www.bunnings.com.au/235-x-19mm-1-2m-dar-pine-premium_p8401501) | 8401501 | 1 | $25.81 | $25.81 | Hook board 340 mm + heater backboard 400 mm. 460 mm left over |
| 3 | [42 x 19mm 1.2m DAR Pine Standard](https://www.bunnings.com.au/42-x-19mm-1-2m-dar-pine-standard_p8401487) | 8401487 | 1 | $5.02 | $5.02 | Top batten, cut to the inside width (about 450 mm) |
| 4 | [Taskmaster 85 x 4.8 x 24mm 316 Stainless Steel Ceiling Hook - 2 Pack](https://www.bunnings.com.au/taskmaster-85-x-4-8-x-24mm-316-stainless-steel-ceiling-hook-2-pack_p0238008) | 0238008 | 6 | $5.03 | $30.18 | The 12 meat hooks |
| 5 | [Jumbuck Rectangular Foil Trays - 20 Pack (325 × 262 × 63 mm)](https://www.bunnings.com.au/jumbuck-rectangular-foil-trays-20-pack_p1132857) | 1132857 | 1 | $12.98 | $12.98 | Drip tray, a fresh one each batch |
| 6 | [Permastik 200 x 150mm Adhesive Screen Patches - 3 Pack](https://www.bunnings.com.au/permastik-200mm-x-150mm-adhesive-screen-patches-3-pack_p0057159) | 0057159 | 1 | $6.78 | $6.78 | Fly screens: 2 intakes + exhaust |
| 7 | [Pinnacle M4 x 30mm Stainless Hex Bolts And Nuts - 12 Pack](https://www.bunnings.com.au/pinnacle-m4-x-30mm-stainless-steel-hex-head-bolts-and-nuts-12-pack_p0247305) | 0247305 | 1 | $5.26 | $5.26 | Load cell M4 end (2) + spares |
| 8 | [Pinnacle M4 x 40mm Stainless Hex Bolts And Nuts - 6 Pack](https://www.bunnings.com.au/pinnacle-m4-x-40mm-stainless-steel-hex-head-bolts-and-nuts-6-pack_p0087631) | 0087631 | 1 | $5.75 | $5.75 | Fan (4) + heater backboard (2) |
| 9 | [Zenith M5 x 35mm 316 Stainless Round Head Bolt And Nut - 4 Pack](https://www.bunnings.com.au/zenith-m5-x-35mm-316-stainless-steel-round-head-bolt-and-nut-4-pack_p2310749) | 2310749 | 1 | $5.70 | $5.70 | Load cell M5 end (2) + spares |
| 10 | [Pinnacle M5 Stainless Hex Nuts - 12 Pack](https://www.bunnings.com.au/pinnacle-m5-stainless-steel-hex-nuts-12-pack_p0130529) | 0130529 | 1 | $3.36 | $3.36 | Spacer nuts at the M5 end |
| 11 | [Pinnacle M4 Stainless Hex Nuts - 12 Pack](https://www.bunnings.com.au/pinnacle-m4-stainless-steel-hex-nuts-12-pack_p0130528) | 0130528 | 1 | $2.98 | $2.98 | Spacer nuts (load cell, backboard) |
| 12 | [Pinnacle M4 Stainless Flat Washer - 12 Pack](https://www.bunnings.com.au/pinnacle-m4-stainless-steel-flat-washer-12-pack_p0130531) | 0130531 | 1 | $2.33 | $2.33 | Under heads and nuts on plastic |
| 13 | [Pinnacle M5 Stainless Flat Washer - 12 Pack](https://www.bunnings.com.au/pinnacle-m5-stainless-steel-flat-washer-12-pack_p0130532) | 0130532 | 1 | $2.46 | $2.46 | Under bolt heads on pine |
| 14 | [Pinnacle M3 x 40mm Stainless Hex Bolts And Nuts - 8 Pack](https://www.bunnings.com.au/pinnacle-m3-x-40mm-stainless-steel-hex-head-bolts-and-nuts-8-pack_p0247300) | 0247300 | 1 | $4.50 | $4.50 | Resistor → plate → backboard (8) |
| 15 | [Pinnacle M3 x 10mm Stainless Hex Bolts And Nuts - 12 Pack](https://www.bunnings.com.au/pinnacle-m3-x-10mm-stainless-steel-hex-head-bolts-and-nuts-12-pack_p0247291) | 0247291 | 2 | $3.62 | $7.24 | Extra M3 nuts (spacers), the cut-off, mounting modules in the box |
| 16 | [Zenith 1/8" And M3 316 Stainless Flat Washer - 35 Pack](https://www.bunnings.com.au/zenith-1-8-and-m3-316-stainless-steel-flat-washer-35-pack_p2320123) | 2320123 | 1 | $6.02 | $6.02 | Heater bolts |
| 17 | [Zenith 8G x 30mm Stainless Countersunk Long Thread Screws - 8 Pack](https://www.bunnings.com.au/zenith-8g-x-30mm-stainless-steel-counter-sunk-long-thread-screws-8-pack_p2420101) | 2420101 | 1 | $5.00 | $5.00 | Batten ends through the side walls (4) |
| 18 | [Crescent 100mm x 2.5mm Black Cable Ties - 100 Pack](https://www.bunnings.com.au/crescent-100mm-x-2-5mm-black-cable-ties-100-pack_p4431099) | 4431099 | 1 | $2.95 | $2.95 | Wire routing, sensor hanger |
| 19 | [Scotch-Mount Extreme Double-Sided Mounting Strips](https://www.bunnings.com.au/scotch-mount-2-54-x-7-62-cm-extreme-double-sided-mounting-strips_p3950483) | 3950483 | 1 | $9.77 | $9.77 | Reed switch and magnet |
| | **Materials subtotal** | | | | **$161.99** | |

**Tools (skip any you own):**

| Item | I/N | Price | Used for |
|---|---|---|---|
| [Craftright 5 Piece Downlight Holesaw Set (70/72/90/92 mm, 10 mm shank)](https://www.bunnings.com.au/craftright-5-piece-downlight-holesaw-set_p0131608) | 0131608 | $8.98 | Three 72 mm holes in the tub. Made for plasterboard; fine for 2–3 mm plastic |
| [Craftright 500mm Hand Saw](https://www.bunnings.com.au/craftright-500mm-hand-saw_p0490022) | 0490022 | $6.98 | 3 straight cuts in pine. Bunnings' cutting service won't do pieces under 600 mm |

You also need: a drill with 2.5, 3, 3.5, 4.5, 5.5, 9 and 12.5 mm bits (a step bit makes the box holes easy), a screwdriver, 5.5/7/8 mm spanners, a soldering iron, and a tape measure.

**Hardware total: $161.99 materials + $15.96 tools = $177.95.**

**Grand total: about $496** for everything ($318.56 electronics + $177.95 hardware), before delivery. Without the optional items and the tools: **about $458**.

---

## 8. Wiring

![Heater power and safety chain](final_wiring.svg)

**The heater has three independent "off" switches:**
1. The breaker (overcurrent).
2. The relay. It's held on only while the 70 °C cut-off is closed and the 5 V supply is alive.
3. The MOSFET. The 10 kΩ pull-down holds it off whenever the code isn't driving it high.

Any one of them can stop the heater without the others.

| From | To | Wire |
|---|---|---|
| Brick plug | PS0524 socket on the box (centre = +) | — |
| Socket + | Breaker → WAGO "12 V" | 18 AWG red |
| Socket − | WAGO "GND" | 18 AWG black |
| WAGO 12 V | Relay **COM** | 18 AWG |
| Relay **NO** | Heater + (resistor 1). R1 → R2 → R3 → R4 linked in series on the plates | 18 AWG silicone, down the back corner |
| Heater − (resistor 4) | MOSFET module load − | 18 AWG silicone |
| MOSFET module GND | WAGO GND | 18 AWG |
| MOSFET SIG | **GPIO 18**, plus 10 kΩ to GND | 22 AWG |
| WAGO 12 V / GND | Buck IN | 22 AWG is fine (0.3 A) |
| Buck 5 V | FireBeetle **VCC**, and the cut-off's first wire | 22 AWG |
| Cut-off's second wire | Relay module **VCC**. Relay **IN → GND**, relay **GND → GND** | 22 AWG pair, beside the heater pair |
| Fan pin 1 / 2 / 3 / 4 | GND / 12 V / **GPIO 35** (+10 kΩ to 3.3 V) / **GPIO 23** | Fan's own lead into a side gland |
| Load cell red / black / green / white | Amplifier E+ / E− / A+ / A−. Amplifier CLK → **GPIO 19**, DAT → **GPIO 34**, VCC → 3.3 V | Cell's own lead into a base gland (extend with 22 AWG if short) |
| SHT31 VCC / GND / SDA / SCL | 3.3 V / GND / **GPIO 21** / **GPIO 22** | Probe lead into a base gland |
| Door switch | GND and **GPIO 36** (+10 kΩ to 3.3 V) | Its lead into a side gland |
| LEDs | GPIO 25 / 26 / 14 / 13 / 4 / 2 → 330 Ω → LED → GND | Inside the box |
| Button | **GPIO 15** → button → GND (internal pull-up) | Inside the box |

**The pin map is exactly PLAN.md §7. Nothing moves.**

**Fan PWM note:**
- PC fans pull their PWM pin up internally.
- If that pull-up goes to 5 V, a few microamps leak into the 3.3 V pin. Most builds drive it directly without trouble.
- If you'd rather be strict, use the 2N7000 as a switch to ground. The firmware then inverts the PWM value (step 5).

---

## 9. Build steps

**Before cutting:**
- Stand the tub on one end with the lid facing you.
- Measure the inside height at the back, and the inside width just under the top at about 230 mm back from the lid.
- Write both down.

1. **Cut the pine** (hand saw):
   - From the 235 board: a **340 mm** hook board and a **400 mm** heater backboard.
   - From the 42 × 19: the **top batten**, 2 mm shorter than the inside width you measured.
2. **Hook board:**
   - Draw a line down the middle, front to back (the 235 mm way).
   - Mark 3 rows, 27.5, 117.5 and 207.5 mm from the front edge.
   - Mark 4 columns, 50, 130, 210 and 290 mm from the left end.
   - Drill 3 mm pilot holes, 15 mm deep. Screw in the 12 hooks so each opening faces front or back.
   - Drill 2 clearance holes on the centre line, 15 mm apart, centred on the board centre. Use 4.5 mm for M4 or 5.5 mm for M5: check which thread the cell's **free** end has.
3. **Batten:** drill 2 matching clearance holes, 15 mm apart across its width, at the middle of its length.
4. **Bench-assemble the scale:**
   - Batten → bolt down through it → spacer nut(s) → **fixed end** of the cell (the end the wires come out of).
   - **Free end** → spacer nut(s) → bolt up through the hook board, with a washer under the head.
   - Bolt rules (they keep each bolt tip inside the cell):
     - **M4 end:** M4 × 30 with **1** spacer nut.
     - **M5 end:** M5 × 35 with **2** spacer nuts.
   - Spin each spacer nut tight onto the wood first, then screw the bolt into the cell. Don't over-tighten into the aluminium.
   - Check that the board hangs level and that only the free end touches it.
5. **Holes in the tub:**
   - **Top:** a 72 mm fan hole at the back, its centre about 55 mm from the back wall. Then the 4 fan-bolt holes (4.5 mm, 71.5 mm square).
   - **Under where the electronics box will sit:** 3 × 12.5 mm holes for the PG7 glands.
   - **Each side wall:** a 72 mm intake, its centre about 100 mm above the floor and 95 mm in front of the back wall.
   - **Back wall:** 2 × 4.5 mm holes for the backboard. Mark them through the board, with its bottom edge 70 mm above the floor.
   - Clean off any plastic burrs.
6. **Fit the scale:**
   - Lift the batten + cell + board unit into the tub.
   - Set the batten about 5 mm under the top wall (the bolt heads need that gap), with its centre 55 mm behind the box's front–back centre.
   - Drive two 8G × 30 screws through each side wall into the batten ends. Use 2.5 mm pilots and an M4 washer under each head.
   - **Check:** at least 55 mm of air from the board to every wall, and nothing touching the board, hooks or cell except at the two cell ends.
7. **Heater:**
   - Put a thin smear of thermal paste under each resistor.
   - Bolt each resistor to the middle of a plate with 2 × M3 × 40 through two diagonal mounting holes. These 50 W housings take M3, but check yours before drilling. Order: head → resistor → plate → nut (tight) → 2 spacer nuts.
   - Lay the 4 plates out 2 × 2 on the backboard, 10 mm apart, and mark through. Drill 3.5 mm. Push the bolts through and fit a washer and nut behind.
   - Bolt the ST3823 cut-off to the outer bottom corner of a lower plate (M3 × 10).
   - Solder the resistors in series with short 18 AWG links: R1 → R2 → R3 → R4. Leave the heater pair (red to R1, black to R4) and the cut-off pair long enough to reach the top.
   - Bolt the backboard to the back wall with M4 × 40: board → 3 spacer nuts → wall → washer → nut. The gap keeps the backboard's bolt tails off the wall and slows heat loss through it.
8. **Fly screens:** stick a screen patch over each intake on the **outside**, and over the fan hole on top. Wipe the plastic with methylated spirits first.
9. **Fan:** bolt it on top with its airflow arrow pointing **up/out**. Use 4 × M4 × 40 with washers; this clamps the patch.
10. **Electronics box:**
    - Front face: 6 LED holders (8.7 mm holes, 20 mm apart) and the button (16 mm).
    - Back face: the DC socket and the breaker (12 mm).
    - Sides: 2 PG7 glands (fan lead, door-switch lead).
    - Fit the 3 base glands through *both* the box base and the tub top; they hold the box down.
    - Mount the protoboard (FireBeetle on headers, amplifier, MOSFET, relay, buck) with M3 × 10.
11. **Run the wires:**
    - Heater pair + cut-off pair: up the back corner, cable-tied every 15 cm through pairs of small holes, then up through a base gland.
    - Load cell lead and SHT31 lead: through the other two base glands.
    - Hang the SHT31 probe about 30 mm under the top, beside the fan hole, with a cable tie.
12. **Door switch:** reed on the tub rim, top-front corner. Magnet on the lid, opposite it, within 10 mm. Use mounting strips.
13. **Tray:** a foil tray on the floor, centred under the hooks.

**Tests (these fit the existing build order):**
- **Step 4 (scale):**
  - Calibrate with a known weight (for example a 1 L bottle of water, about 1.0 kg) hung on a hook.
  - Then leave the empty rack logging overnight. Weight vs SHT31 temperature gives your cell's drift in g/°C (§4).
- **Step 5 (fan):** check the speed reading. Stop the blades with a finger (lightly): the stall must be flagged.
- **Step 6 (heater, on the bench, plates on the backboard):**
  - Tape the SHT31 probe to a plate and run 100 % for an hour. Expect about 25–30 °C above the room.
  - Warm the cut-off with a hair dryer: the relay must click off (its LED goes out) and come back at about 58 °C.
- **Step 11 (24 h empty run):** confirm the box sits 2–3 °C above the room, and take the drift slope again in the real box.

---

## 10. Firmware notes (nothing changed yet)
- **Amplifier:** the Makerverse board's HX710 answers to standard HX711 code at gain 128 (25 clock pulses), which is the default. Pins are unchanged.
- **Door:** magnet near = switch closed = LOW on GPIO 36. Rename lid → door, as already planned for step 4.
- **Temperature compensation of the scale (new, step 4/11):**
  - `weight_corrected = weight_raw − k × (T_now − T_start)`
  - `k` comes from the overnight empty-rack log.
- **Targets out of reach:** the bare tub only lifts 2–3 °C. The existing "target out of reach" rule (PLAN §4) covers this. Consider raising the 10 m³/h fan cap toward 20 m³/h when the heater is already at 100 %, since RH then matters more than temperature.
- **The relay interlock is invisible to the firmware.** It needs no pin. The "heater stuck" alarm still applies.
- **Fan PWM:** only if you fit the 2N7000, invert the duty.

---

## 11. Considered and ruled out (so we don't repeat it)
| Idea | Why not |
|---|---|
| Cake cooling rack + P-clips (v4) | Thin wires bend near a single clamp, and the S-hooks need a second store. The pine board is stiffer and simpler |
| Kmart items | Not needed: Bunnings covers the hooks and the tray |
| Silicone pad heater | No reliable 12 V ~40 W pad at Core, Jaycar or RS under $170 |
| KSD301 in series with the heater | Rated 100 mA at 32 V DC. Replaced by the relay interlock |
| Insulated cooler box | Too short inside, $89+, and would need a 45 °C air cut-off. Parked as an upgrade (below) |
| Adjustable buck modules | Need a multimeter to set |
| 10 kg load cell | SF 1.1 |
| 4 cells under the box | ±6 h on "done" (DESIGN_CALCS §5) |

**Upgrade path (VERSION2):**
- Wrap the tub in foil bubble-wrap insulation. The heat lift rises about 2.5× (to about 5 °C).
- But then a stuck-on heater could reach about 40 °C.
- So add a **45 °C NC thermal switch in series in the relay-coil wire**. It only carries 76 mA, so any small thermal switch works. No other change.

---

## 12. Verification log (2026-11-09)
- **Core Electronics:**
  - Every SKU above was opened on core-electronics.com.au and its price and availability read from the product page.
  - Back-orders: 20 kg load cell (CE08687, no dispatch date shown), 5 A breaker (AS5505, 10–16 Nov), door switch (CE09248, 17–23 Nov).
  - Everything else was in stock.
- **Jaycar:** ST3823 and PS0524 product pages were opened; both in stock online.
- **Mwave:** AC40981 page opened; in stock, $12.00.
- **Bunnings:** every I/N above was matched to its product listing and online price. Tub dimensions (750 × 520 × 380 mm), board sizes, tray size (325 × 262 × 63 mm), hook size and 316 grade come from the product pages.
- **Mean Well RCM:** Mean Well Australia's SAA approval certificate lists GST60A12 under the RCM mark. Confirm the tick on the label.
- Prices change. Re-check on the day you order.
