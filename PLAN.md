# Smart Biltong Box — Build Plan

**Goal:** plug it in, hang the meat, press start. The box keeps the conditions right, knows when the biltong is done, and shows its progress on the box itself. Wi-Fi and phone messages are added last.

**How we work:** a teaching build. One small step at a time, each one explained and tested before the next.

---

## 1. How it works

| Job | How |
|---|---|
| **Keep conditions right** | The heater holds the air temperature; the fan speeds up or slows down to keep humidity in range |
| **Know when it's done** | The box sits on a scale; done = target % weight lost (wet / medium / dry, picked with the button) |
| **Show progress** | A row of 6 LEDs on the front shows the phase, the chosen profile, and any fault |
| **Stay safe** | Hardware cut-offs that work even if the code crashes, plus software checks |
| **Be robust** | Unplug any sensor and the box carries on safely, flags it, and recovers when it's plugged back in |
| **Remember** | Settings, scale calibration and the current batch are saved, so a power cut doesn't lose anything |
| **Connect (last)** | Wi-Fi dashboard + phone messages for phase changes, progress, done and faults |

### Phases
`READY → DRYING 1 (surface) → DRYING 2 (main) → FINISHING → DONE`
Plus `PAUSED` (door open) and `FAULT` (something's wrong).

---

## 2. The box

> **Updated 2026-11-22 to the as-built design.** The box is the storage tub in [design/FINAL_BUILD.md](design/FINAL_BUILD.md) (chosen 2026-11-16). The electronics are [design/SCHEMATIC.md](design/SCHEMATIC.md) ("v5 as built"), which wins wherever the two differ. The plywood box, the v4 simple build ([design/SIMPLE_BUILD.md](design/SIMPLE_BUILD.md)) and the pine box ([design/BOX_BUILD.md](design/BOX_BUILD.md)) are not used.
>
> The tub's numbers come from `python design/final_calcs.py` (FINAL_BUILD §4). They were worked out for a 36 W heater; the rechecks for the 60 W pads are in FINAL_BUILD's header note.

> **As built (confirmed 2026-12-08):** box 1 is a **Tactix 80 L** heavy-duty storage box, not the All Set 100 L below. The heights and heat numbers in this section were worked out for the 100 L tub. The parts list is [BOM.md](BOM.md).

**What it is:**
- An **All Set 100 L heavy-duty storage tub** (Bunnings 0406871, 750 × 520 × 380 mm outside) **stood on its end**. About 690 mm high inside.
- Its clip-on lid is the **front door**, held shut by **2 toggle latches**.
- A **base board** (about 600 × 450 mm) is screwed under the bottom end.
- Bare plastic, no insulation. It loses about 6.7 W per °C, so the 60 W heater lifts the air only about **+4 to +5 °C** above the room in main drying. Drying is slower in winter; that's accepted, because the scale still stops at the right weight.

**Where it lives: indoors only** (pantry, laundry, spare room). No porch, no garage.

**Capacity:** 2.5 kg of traditional South African strips per batch.
- Strips are 2–3 cm thick, about 6 cm wide and 20–35 cm long, cut with the grain from silverside or topside. That's about 250 g each, so 10 strips make 2.5 kg.
- **12 hooks**, so there's room for 3 kg of typical strips.

### Inside, top to bottom
| Part | Where | Notes |
|---|---|---|
| **Fan** (Foxconn PVA080G12Q, 80 mm) | On top, outside, over a 72 mm hole at the **back** (centre about 55 mm from the back wall) | Blows **up and out**. A fly-screen patch is clamped under it. It's strong (about 60 CFM free air against the ~9 CFM needed), so it mostly runs at 20–30 % |
| **Electronics box** | On top, in front of the fan | LEDs and button on its front face. The 0.91" OLED is mounted upright (LATER.md #12) |
| **Top batten** (42 × 19 pine) | Across the inside, just under the top wall, screwed through each side wall into its ends | Fitted **on edge** (42 mm vertical) for stiffness. FINAL_BUILD §3 shows it laid flat, so everything below it sits about 23 mm lower than that heights table |
| **Load cell** (one **10 kg** bar) | Under the batten, running front to back | Fixed end (the wire end) under the batten, free end over the box centre |
| **Hook board** (340 × 235 × 19 pine) | Bolted under the cell's free end, centred | At least 55 mm of air to every wall, so **only the board, hooks and meat are weighed** |
| **Hooks** (12 × 316 stainless, screw-in) | The board's underside: 4 across × 3 deep, 80 mm apart left–right, 90 mm front–back | Openings face front or back, so the strips hang face to face with 65 mm air gaps |
| **SHT41** temp/humidity sensor | About 30 mm under the top wall, beside the fan hole | Measures the air on its way out |
| **Meat** | Below the hooks | Up to 35 cm strips. Hang the longest ones in the front row, away from the heater |
| **Heater** (2 × 30 W silicone pads) | Low on the back wall, below and behind the meat | On their plate. The 60 W replaces FINAL_BUILD's 36 W resistor block |
| **Intakes** | One 72 mm hole in each side wall, centre about 100 mm above the floor and 95 mm in front of the back wall | Right beside the heater. Fly-screen patch on the **outside** |
| **Drip tray** (foil, 325 × 262 mm) | On the floor, centred under the strips | **Not weighed.** A fresh one each batch |
| **Door switch** (reed + magnet) | Reed on the tub rim at the top-front corner, magnet on the lid | Switched off in the firmware until it's mounted (LATER.md #5) |

**The load cell's limit:** a full rack is about 6.8 kg and the 10 kg cell's safe overload is 15 kg. **Hang strips without pressing down on the board.** A 20 kg cell (CE08687) is a drop-in swap if it's ever needed.

**Airflow:** room air comes in through the two low side holes, warms on the heater, rises up the back and through the gaps between the strips, flows round the edges of the hook board and leaves through the fan on top. The fan works with the natural rise of warm air (the chimney effect), not against it.

**Stuck-on heater** (MOSFET failed short, code dead, fan stalled): the bare tub tops out at about **35 °C in a 26 °C room** and **39 °C in a 30 °C room**. That would spoil a batch but isn't a fire risk, so no relay or thermal cut-off is fitted. **If the tub is ever wrapped or insulated, fit a 40–45 °C normally-closed cut-off first** (LATER.md #10).

**Drawings:** front view and side section in [design/FINAL_BUILD.md](design/FINAL_BUILD.md) §3. They still show the resistor heater, the relay chain and the batten laid flat.

Everything electrical is fixed to the tub. The lid, the tray and the meat come out freely. Only the hook board touches the scale.

---

## 3. Sensors and what each is for

| Sensor | Where | Used for |
|---|---|---|
| Temp/humidity (SHT31) | Under the roof, near the fan opening | The main control loop: heater and fan. **For now, the kit's DHT11 stands in for it** (on the SDA pin, GPIO 21). It's ±2 °C / ±5 %RH, fine for learning; buy the SHT31 before real batches |
| Scale (one 20 kg bar load cell + HX711) | Under the roof; the meat rack hangs from it | % weight lost → phases and "done". Only the rack and meat are weighed, so drips, the door and the tray don't affect it |
| Fan speed (built into the 4-pin fan) | — | Proves the fan is spinning; the heater is blocked if it isn't |
| Door switch (reed + magnet, from the kit) | Door frame, latch side | Door open → pause, heater off, ignore weight changes (your hands are on the rack) |

**Why the door switch matters for weight:** while you load or check the meat, your hands push and pull on the rack. The box freezes weight tracking while the door is open, waits a few seconds after it closes for the rack to stop swinging, then carries on. (The tray switch from the old design is gone. The tray is inside the door now.)

---

## 4. Behaviour

### LED row (front)
| LED | Normal | Other uses |
|---|---|---|
| 1 green | Power on; blinking = paused (door open) | — |
| 2–4 amber | Drying 1 · Drying 2 · Finishing (current one blinks) | In READY: shows the chosen profile (wet / medium / dry) |
| 5 blue | Done | — |
| 6 red | Fault; the number of blinks = which fault | — |

### Button
- **Short press** in READY: cycle the profile (wet → medium → dry).
- **Long press:** start the batch. Long press while running: stop.

### Robustness rules (built in from the first lesson)
- Every part reports itself as **OK** or **missing**. A missing part never freezes the board.
- **Temp sensor missing** → heater OFF, fan on, red LED.
- **Scale missing** → keeps drying safely on temp and humidity alone; you decide when it's done.
- **Fan stalled** → heater OFF, red LED.
- Parts that come back are picked up again automatically.
- **Power cut** → the batch resumes where it left off.
- **Watchdog:** if the code hangs, the board reboots with the heater OFF.
- **Humidity above 80 % for over 2 h** → warning (mould risk).

### Heater safety layers
The resistor heater does **not** limit its own temperature. With insulation, a stuck-on heater (MOSFET failed short and the code dead) would take the box to about 49 °C in a warm room. So these layers each work without the others:
1. Software: the heater only runs if the fan is spinning, the door is shut, the sensor is OK and the air is below 35 °C. It also raises a **"heater stuck"** alarm if the temperature keeps rising while the heater is commanded off.
2. **Box-air cut-off:** KSD301, 45 °C, normally closed, under the roof, in series with the heater.
3. **Plate cut-off:** KSD301, 75 °C, normally closed, on the heater plate (normal maximum is about 62 °C).
4. A 5 A blade fuse on the 12 V line, plus the power supply's own current limit.
5. The MOSFET is held OFF by default (boot, crash, unplugged).

### Control sanity rules (no "going crazy")
The trap: the box wants a number to change, pushes the heater or fan harder, the number doesn't move because it physically can't, so it keeps pushing until everything is maxed. Rules to stop that:
1. **Know when it's pushing for nothing.** If an output has been at its maximum for a set time (e.g. 30 min) and the reading hasn't moved toward the target, the box **stops escalating**. It settles on sensible fixed settings and flags **"target out of reach"** (LED + message).
2. **No wind-up.** While an output is maxed, the controller stops building up "pressure" internally. When conditions change, it responds straight away instead of overshooting.
3. **Clear priorities:** safety, then the temperature ceiling (never above 35 °C), then temperature, then humidity, then speed. The fan is never pushed so hard for humidity that it drags the temperature below its target, and vice versa.
4. **Slow and steady.** Decisions use averaged readings (over minutes, not seconds). Outputs change gradually, and small wobbles around the target are ignored. No flip-flopping.
5. **Check the effect.** After a change, wait, then see whether it helped. If it didn't, don't keep doing more of it.
6. **Out of reach is OK.** A hot summer room or damp weather can make a target impossible. The box then does the best it can, accepts a longer batch, and tells you why.

### Known limit
The box can heat but **can't cool**. When the room is hotter than the target (above about 28 °C in summer), it runs at the best safe settings and the batch takes longer or finishes drier. The "out of reach" rule above covers this.

---

## 5. The perfect biltong: drying recipe

Based on published drying research and experienced makers.

**What matters:**
- **Steady airflow:** a constant gentle breeze, not a blast.
- **Moderate warmth:** about 25–30 °C, **never above 35 °C**, or it starts to cook.
- **Humidity not too low:** if the air is very dry, the outside seals hard before the middle dries out (called "case hardening"), which traps moisture inside.

### Phase targets (starting points, tuned after the first batches)
| Phase | Air temp | Humidity | Fan | Moves on when |
|---|---|---|---|---|
| **Surface dry** | 22–24 °C | Pull down from wet to ≤ 60 % | 60–80 % | 12 h passed |
| **Drying** | 27–28 °C | 40–50 % | 40–60 %, steady | 80 % of the target loss reached |
| **Finishing** | about 25 °C | 45–55 % | 30–40 % | Target loss reached |
| **Done** | Heater off | — | About 25 % (keeps air moving) | You unload it |

- The cooler start (≤ 24 °C) protects the fat from going rancid while the surface dries.
- The gentler finish lets the middle catch up with the outside, so the texture is even.
- **Anti case-hardening:** if humidity drops below about 35 %, the fan slows down.

### "Done" targets: % of starting weight lost (adjustable)
| Profile | Target | Notes |
|---|---|---|
| Wet | about 45 % | Soft middle; keep in the fridge and eat within days |
| Medium | about 52 % | The all-rounder |
| Dry | about 62 % | Long-keeping; similar to commercial dry biltong |

For reference, one lab study at 35 °C reached about 50 % loss after 66 h and 65 % after 96 h. Expect **3–5 days** in this box.

### What the box can't do for you
- **Food safety comes from the salt and vinegar cure plus drying.** The box never cooks the meat, so cure it properly.
- **Consistency starts at the cutting board:** strips cut to the same thickness (about 2–2.5 cm), from the same cut of meat, patted dry before hanging.

---

## 6. Dashboard (step 15)

One page served by the board, updating live. Sections:
- **Header:** batch number, profile, start time, how long it's been running, current phase, sensor health.
- **Progress bar:** % lost against the target, plus the **predicted finish time**. The prediction comes from fitting a curve to the weight history.
- **Live tiles:**
  - air temp vs target
  - humidity vs target
  - weight now vs start
  - drying rate (g/h)
  - heater %
  - fan % + rpm
  - door status
  - uptime and fault count
- **Phase timeline:** a bar showing when each phase started and ended.
- **Charts over the whole batch:**
  - weight lost % with the target line and the predicted path
  - temperature vs target
  - humidity vs limit
  - heater and fan output
- **Events log:** phase changes, door opened, faults, power cuts.
- **Controls:** start/stop, profile, change targets, tare/calibrate the scale.
- **History:** past batches with their curves overlaid, so you can compare them and fine-tune towards "perfect every time". Each batch can be exported as CSV.

**Data is recorded from step 8 onward** (every minute, to the board's flash memory), so by the time the dashboard exists, the first batches are already there to chart.

---

## 7. Parts (as built) and pin map

> **Updated 2026-11-22.** Electronics from [design/SCHEMATIC.md](design/SCHEMATIC.md) ("v5 as built", with its reference designators); box parts from [design/FINAL_BUILD.md](design/FINAL_BUILD.md) §7, which has the Bunnings item numbers, prices and links.
>
> **The final parts list is now [BOM.md](BOM.md) (2026-12-08):** quantities, sources, prices and photos of box 1. Where this section and BOM.md differ (the meat hooks, the door), BOM.md follows the photos.

### Electronics
| Ref | Part | Notes |
|---|---|---|
| PS1 | SHNITPWR **12 V 10 A** adapter (Amazon AU) | The only mains part. Check its RCM mark. The box draws about **6.0 A** at most (heater 5.0 + fan 0.65 + buck 0.3) |
| J1 | **XT30** pair, 25 A (Core CE09702 / CE09703) | Female on the supply lead, male on the box. **Unplug it before plugging in USB** |
| F1 | 10 A protection right after J1 | SCHEMATIC draws a 10 A blade fuse; the one fitted is a 10 A push-button resettable breaker. It's there for a short circuit |
| X1, X2 | WAGO 221-415 5-way lever connectors | X1 = +12 V bus, X2 = GND bus. Slot table in SCHEMATIC.md |
| U1 | FireBeetle 2 ESP32-E (DFR0654) | Owned. 16 MB flash, 2 MB PSRAM |
| U2 | DFRobot DC-DC buck 7–24 V → 5 V 4 A (DFR0831) | Fixed 5 V → U1 VCC. Also the FireBeetle's ground link to the GND bus: on USB without it, jumper a U1 GND pin to X2 slot 5 |
| U3 | HW-517 MOSFET module, 2 × AOD4184, low side, 10 A / 30 V (Core CE09733) | Switches the heater, time-proportioned on a 2 s period |
| HTR1, HTR2 | 2 × Yieidui 12 V **30 W** silicone pads, 4.8 Ω each | In parallel: about 2.4 Ω, **60 W, 5 A**. Capped at 60 % in the firmware for now (`HEATER_MAX_PCT`, LATER.md #7) |
| M1 | **Foxconn PVA080G12Q**, 80 mm 4-wire PWM fan, 12 V 0.65 A, about 900–4,600 rpm | Owned. Replaces the planned Arctic P8. Its PWM pin idles at 4.5 V: drive it push-pull from GPIO23, never open-drain |
| LC1 | **10 kg** bar load cell (Core CE08686) | Safe overload 15 kg: don't press on the board |
| U4 | Makerverse load-cell amplifier, **HX710** chip (Core CE08248) | Answers HX711 code at gain 128 |
| U5 | Adafruit **SHT41** temp/RH, I²C 0x44 (ADA5776) | Replaces the planned SHT31 and the DHT11 stand-in |
| U6 | **0.91" SSD1306 OLED, 128 × 32**, I²C 0x3C | Mounted upright (32 px wide × 128 tall), LATER.md #12. SCHEMATIC.md drew the 0.96" CE09437: same bus and address |
| S1 | Reed switch module (kit), on-board 10 kΩ pull-up, + magnet | The door switch. Off in the firmware until it's mounted (LATER.md #5) |
| SW1 | Momentary push button (kit) | |
| D1–D6, R1–R6 | 5 mm LEDs (green, 3 yellow standing in for amber, blue, red) + 330 Ω | |
| R7 | 10 kΩ heater pull-down, across U3's signal pins | Keeps the heater OFF through boot, even if the GPIO18 jumper comes loose |
| R8, C1 | 4.7 kΩ pull-up (GPIO35 → 3V3) + 100 nF (GPIO35 → GND) | Fan tach pull-up and noise filter |
| R9 | 10 kΩ pull-up, GPIO34 → 3V3 | HX_DOUT: a loose Dout wire reads "never ready" instead of random. Still to fit (LATER.md #13) |
| — | 18 AWG wire for +12 V, GND and the heater (about 6 A); jumpers for signals | |
| — | *Optional:* 2N7000 MOSFET | Fan PWM buffer, only if LATER.md #1 needs it (then `FAN_PWM_INVERTED = true`) |

**Not fitted** (FINAL_BUILD.md had them; SCHEMATIC.md dropped them): the 4 × 1 Ω resistor heater and plates, the relay, the 70 °C cut-off, the Mean Well 5 A brick with its 2.5 mm socket, and the 5 A breaker.

### Box (Bunnings)
| Part | Notes |
|---|---|
| All Set 100 L heavy-duty tub with flat lid (0406871) | The box, stood on end; the lid is the door |
| 235 × 19 pine | Hook board, 340 mm |
| 42 × 19 pine | Top batten, cut to the inside width, fitted on edge |
| Base board, about 600 × 450 mm | Screwed under the tub's bottom end (added during the build) |
| 2 toggle latches | Hold the lid on as the door (added during the build) |
| 6 × 2-pack Taskmaster 316 stainless ceiling hooks (0238008) | The 12 meat hooks |
| Foil trays, 20 pack (1132857) | Drip tray, a fresh one each batch |
| Adhesive fly-screen patches (0057159) | 2 intakes + the exhaust |
| M4 / M5 stainless bolts, spacer nuts and washers | Load cell ends and the fan. Sizes and the bolt rules are in FINAL_BUILD.md §7 and §9 |
| 8G × 30 stainless screws | Batten ends through the side walls |
| Cable ties, double-sided mounting strips | Wire routing and the sensor hanger; the reed and magnet |
| 72 mm downlight hole saw, hand saw | Tools: three 72 mm holes, three pine cuts |

FINAL_BUILD.md §7's M3 bolts and washers were for the resistor heater.

### Pin map (decided in lesson 1, so nothing needs rewiring later)
The board label is what's printed next to the pin; the GPIO number is what the code uses (`firmware/include/pins.h`). It's the same as SCHEMATIC.md's U1 table.

| Job | Board label | GPIO | Notes |
|---|---|---|---|
| LED 1 green (power / paused) | D2 | 25 | |
| LED 2 amber (Drying 1 / wet) | D3 | 26 | Yellow LED |
| LED 3 amber (Drying 2 / medium) | D6 | 14 | Yellow LED |
| LED 4 amber (Finishing / dry) | D7 | 13 | Yellow LED |
| LED 5 blue (done) | D12 | 4 | |
| LED 6 red (fault) | D9 | 2 | Also the on-board LED, which copies the red LED. Strapping pin: the LED keeps it low at boot |
| Button | A4 | 15 | To GND; uses the chip's built-in pull-up |
| I²C SDA / SCL | SDA / SCL | 21 / 22 | Shared bus, 100 kHz: SHT41 (0x44) and the OLED (0x3C, on the board's second SDA/SCL pins). Pull-ups are on the modules; don't add more |
| Heater MOSFET | SCK | 18 | R7 10 kΩ pull-down at U3 keeps it OFF at boot |
| Fan PWM | MOSI | 23 | 25 kHz, push-pull |
| HX710 clock | MISO | 19 | |
| HX710 data | A2 | 34 | Input-only pin. R9 10 kΩ pull-up to 3.3 V |
| Fan speed (tach) | A3 | 35 | Input-only. R8 4.7 kΩ pull-up to 3.3 V + C1 100 nF to GND |
| Door reed switch | A0 | 36 | Input-only. Pull-up on the reed module. Was "lid" in the code (rename: LATER.md #6) |
| (spare) | A1 | 39 | Input-only. Was the tray switch; free now |

**Pins to avoid:**
- GPIO 0, 5 and 12: the chip reads these at power-on to decide how to boot.
- GPIO 1 and 3: the USB serial link.
- GPIO 16 and 17: used by the PSRAM on this board.

---

## 8. Build order

Core function first, connectivity last. All code is non-blocking (`millis()` timers), so Wi-Fi slots in at the end without rework. The box (step 9) can be built any time alongside the electronics lessons.

| # | Step | Done when |
|---|---|---|
| 0 | ✅ Board check | Beetle confirmed: 16 MB flash, 2 MB PSRAM |
| 1 | ✅ LED row + button | Profile can be chosen; a pretend batch steps through the LEDs |
| 2 | ✅ Temp/humidity sensor (DHT11 stand-in) | Live readings in the Serial Monitor; unplugging it is handled |
| 3 | ✅ Lid switch → becomes the **door** switch (rename in code; the tray switch code gets removed) | Pause/resume works |
| 4 | Scale (one 20 kg bar cell + HX711 + rigid hanger bar) | Calibrated; weight shown; door events handled; unplugging it is handled |
| 5 | Fan | Speed control + RPM reading; a stall is detected |
| 6 | Heater (on the bench, on a metal tray) | Holds temperature; every safety cut-off tested |
| 7 | Phases + done logic | A full pretend batch runs on the bench with sped-up timings |
| 8 | ✅ Saving + batch logging + power-cut resume (done early; weight/fan/heater columns fill in as those parts arrive) | Unplug mid-batch → resumes correctly; every minute is logged |
| 9 | Build the box | Plywood box, door + seal, foam insulation, load-cell block + hanger bar + rack, tray runners, intake slots, roof fan opening, sealed and cured |
| 10 | Fit and wire the electronics | Everything mounted; 12V only |
| 11 | Empty test run, 24 h | Stable temperature; safety confirmed |
| 12 | First real batch | Biltong 🎉 |
| 13 | Wi-Fi | Board reachable at `biltong.local` |
| 14 | Phone messages | Phase changes, progress and done arrive on your phone |
| 15 | Dashboard | Live readings, charts, batch history |

---

## 9. Decided
- **Batch size:** 2.5 kg of wet meat (revised from 10 kg → 5 kg on 2026-11-08, then → 2.5 kg on 2026-11-09).
- **Access:** one front door (the lid and tray drawer are gone, 2026-11-09).
- **Design numbers:** see [design/DESIGN_CALCS.md](design/DESIGN_CALCS.md) (2026-11-09). The recommendations there (indoors only, insulation, one hanging bar load cell, 38 W resistor heater, fan and electronics on the roof) are adopted into this plan.
- **Location:** indoors only (decided 2026-11-09).
- Everything else gets worked out lesson by lesson during the build.
