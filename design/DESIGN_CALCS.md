# Smart Biltong Box — Design Calculations (v3: indoors, 2.5 kg, front door)

**Date:** 2026-11-09. This replaces v2 from earlier the same day, which was garage/porch rated, used small 105 g strips, an 86 W heater and an S-type cell.

**Reproduce:** every number here comes from [`box_calcs.py`](box_calcs.py). The full output is in [`box_calcs_output.txt`](box_calcs_output.txt). Each assumption is a named constant at the top, so you can change one and re-run:

```bash
python design/box_calcs.py
```

**Jargon:**
- **SF (safety factor):** how many times stronger or bigger something is than it strictly needs to be.
- **W/K:** watts leaking out per °C of difference between inside and outside.
- **m³/h:** cubic metres of air per hour.
- **RH:** relative humidity.

---

## 0. What changed from v2, and why

| Your concern | v2 | v3 |
|---|---|---|
| Traditional South African strips | 24 hooks for small 105 g strips | **12 hooks** for 2.5 × 6 × 30 cm strips (~250 g, up to ~480 g) |
| Heater needs lots of amps | 58–86 W, 4.8–7.2 A, 6.67–10 A brick | **Indoors only: 38 W, 3.2 A. The whole box draws 3.4 A on a 12 V 5 A brick** |
| Where do the holes, heater and tray go? | Fan on the back wall, electronics on the back | **Fan and electronics on the roof.** Intake slots low in both sides. Heater on the floor, tray just above it (diagram in §1) |
| The load cell seemed complex | S-type cell, crossbar, catch ledges | **One bar load cell screwed under the roof, with a rigid hanger bar bolted to it. The rack sits on the bar's ends** ("an upside-down kitchen scale"). One cell, 4 wires |
| How does the rack balance? | (A swinging bridle would tip if loaded unevenly) | **The rigid hanger can't tip.** Square notches in the rack's end plates sit on the square tube, so the rack stays level however it's loaded (§5) |
| What holds the drip tray? | Not specified | **Two 15×15 mm aluminium-angle runners**, one screwed to each side wall at 70 mm. The tray slides on them like an oven tray (§1) |

### Why amps can't simply disappear
- The meat needs a certain amount of **heat**, measured in watts. Amps are just watts ÷ volts. At 12 V, every 12 W costs 1 A.
- So the only real ways to cut amps are to **need less heat**: indoors only, foam on the walls, and accepting that a cold room means a slower batch.
- **Not worth it:** a 24 V supply would halve the amps for the same heat, but the fan and the board are 12 V parts, so it adds a converter and saves nothing.

---

## 1. Box layout

### Meat and hooks
Traditional strips are 2–3 cm thick, cut with the grain from silverside or topside, about 6 cm wide and 20–35 cm long.

| | Size | Weight |
|---|---|---|
| Typical strip | 2.5 × 5 × 20 cm | about 250 g |
| Big strip | 2.5 × 6 × 30 cm | about 480 g |

- **2.5 kg ≈ 10 typical strips.** The box has **12 hooks**: 3 rods × 4 hooks.
  - 12 typical strips is 3.0 kg.
  - **Every part is checked as if all 12 hooks carry big 480 g strips (5.7 kg)**, which is 2.3× the rated load.
- **Hook pitch** (distance between neighbouring hooks): 85 mm, which leaves 25 mm between 60 mm-wide strips.
- **Rod pitch:** 110 mm. Even if a strip twists side-on, there's still a 50 mm gap. Stagger the hooks between neighbouring rods.
- **Rack:** about 360 W × 300 D mm. It hangs **20 mm clear of every wall**. Nothing may touch it, or the weight reads wrong.

### Size
- **Inside:** 400 W × 340 D × 680 H mm (92 L).
- **Outside:** 424 × 364 × 704 mm in plywood. Add 40 mm each way with the foam: about **464 × 404 × 744 mm**, plus the electronics box on the roof.
- **Why it's still tall:** the height is set by strip length, not by the kilograms.

### Front section (as in the chat diagram)
```
            ↑ ↑  air out
   [ELECTRONICS] [FAN]            ← on the roof
 ┌──────────────────────────┐ ← roof (12 mm ply + foam)
 │   ▭═load cell═╗          │ ← 580–680 mm: bar cell on a hardwood block, sensor + 45 °C cut-off
 │ ┏━━━━━━━━━━━━━╩━━━━━━━┓  │   rigid hanger bar (20×20 aluminium tube) bolted to the cell's free end
 │ ┃═══o═══o═══o═══o═══┃   │ ← 530–580 mm: rack (ply end plates notched over the bar + 3 rods)
 │     █   █   █   █        │
 │     █   █   █   █        │ ← 130–530 mm: strips up to 35 cm
 │     █   █   █   █        │
 │                          │ ← 95–130 mm: gap
 │┗▔▔▔▔▔ drip tray ▔▔▔▔▔┛   │ ← 70–95 mm: tray on aluminium-angle runners (one per side wall)
→░   ▬▬ heater plate ▬▬    ░← ← 0–70 mm: plate on 25 mm stand-offs; ░ = intake slots 25–55 mm
 └──────────────────────────┘
```

### Holes: where and why
| Hole | Where | Size | Why there |
|---|---|---|---|
| **Intake slots** | Both side walls, 25–55 mm above the floor (just under the tray runners), front-to-back centred | 2 per side, 120 × 30 mm each (144 cm² in total, 3.8× the fan's area) | Fresh air enters **below the tray**, passes straight over the heater plate, and is warmed before it reaches the meat. Two sides = an even spread |
| **Exhaust** | Roof, back half, centred | A 120 × 120 mm opening. Fly screen stapled across it from inside, then the fan sits over it on a plywood adapter plate | Warm, wet air rises anyway (the chimney effect), so the fan works *with* nature. The bigger screened opening loses 40 % less pressure than a screen on the fan face |
| **Cable hole** | Roof, under the electronics box | One 10–12 mm hole with a grommet or gland | Load cell, sensor, cut-off and heater wires all go up into the electronics box. Every wire is short except the heater pair |
| **Door** | The whole front | — | No holes. Foam seal all round, so air can't short-circuit around the door edges |

### Heater and drip tray
- **Heater:** a 200 × 200 × 3 mm aluminium plate on **25 mm metal stand-offs**, centred on the floor.
  - Its top is painted matt black so it radiates heat well.
  - There's aluminium foil on the floor under it.
- **Drip tray:** sits at 70–95 mm on **two runners**, like an oven tray on oven rails.
  - **Runners:** 15 × 15 mm aluminium angle, full depth, one screwed to each side wall with the flat flange sticking out 15 mm.
  - **Tray:** about **380 × 300 mm** (a common baking-tray size). **Buy the tray first and check it fits:** it must be 10 mm narrower than the inside width so it slides, and 40 mm shorter than the inside depth.
  - **Air path:** the runners close the side gaps, so warm air rises through the **20 mm gaps at the front and back** of the tray. Together those are about 150 cm², bigger than the intake slots.
  - It **completely covers the heater plate**, so fat and water drips can't reach it. The tops of the resistors (43 mm) are 27 mm below the tray.
- **Heater wires:** an 18 AWG pair runs **down the back corner**, clipped to the wall, behind the rack. The 75 °C plate cut-off sits on the plate, in series with the heater.

### Why the fan and electronics go on the roof
1. **Chimney effect:** warm, wet air rises. A roof exhaust pulls the same way. Even with the fan off, there's a gentle natural draft from the low slots to the roof.
2. **Short wires:** the fan, the load cell, the sensor and the 45 °C cut-off are all within about 10 cm of the electronics. Only the heater pair runs the full height.
3. **Away from trouble:** nothing electronic is near drips, the heater or the meat.
4. **You can see it:** the LED row and button face the front, at the top.
5. **Downside:** the exhaust air is humid. Keep the electronics box closed, with cable glands, and point the fan's outlet up and away from it (fan at the back, electronics at the front).

---

## 2. What's already on the market
| Machine | Capacity | Heat | Notes |
|---|---|---|---|
| Butcherquip BCA0001 (commercial) | 25 kg | 750 W | The heater only runs while the fan runs. About 30 W/kg |
| 52 Degrees South box | 2–4 kg | 40 W | 30 × 30 × 50 cm, 2–3 days, indoors |
| Biltong King / Mellerware | small | 40–60 W bulb | Bulb at the bottom, fan at the top. That's the same airflow layout as ours |
| Kalahari KK11 / KK12 / KK16 | 5 / 7 / 25 kg | not published | |

**Lessons:**
- Domestic boxes run about **40 W, indoors, with no temperature control and no scale**. They lift the air about 4–6 °C above the room.
- Our 38 W is in the same class. The extras are the foam, closed-loop control and weighing to a target.

---

## 3. Heat

### 3.1 Where the heat goes
| Heat loss | Formula | Note |
|---|---|---|
| Walls | U × A × ΔT | ΔT ("delta T") = the inside-outside temperature difference |
| Ventilation | ṁ × c<sub>p</sub> × ΔT | Air thrown out by the fan, which has to be replaced and warmed |
| **Latent** | evaporation × 2.43 MJ/kg | Every gram of water the meat gives off takes about 2,430 J. That's 14 W at 20 g/h. **This part can't be insulated away** |

### 3.2 Walls (indoors: still air on both sides)
| Wall | U (W/m²K) | UA, whole box (W/K) |
|---|---|---|
| Bare 12 mm plywood | 3.02 | **4.7** |
| + 20 mm XPS foam outside | 1.11 | **1.7** |

- **XPS** is extruded polystyrene foam board. It insulates about 5× better than plywood.
- **The foam cuts wall loss 2.7×,** and that's what lets the heater shrink.

### 3.3 Drying rates (best estimates; check them with the first batch log)
| Phase | Box target | Evaporation |
|---|---|---|
| P1 surface dry | 23 °C / 60 % | 30 g/h |
| P2 main drying | 28 °C / 45 % | 20 g/h |
| P3 finishing | 25 °C / 50 % | 8 g/h |

**Source:** a lab study reached 50 % loss in 66 h at 35 °C, about 19 g/h on average for 2.5 kg. Drying is faster early on.

### 3.4 Heat needed per room (insulated box)
| Room | P1 | P2 | P3 |
|---|---|---|---|
| Cold winter room, 16 °C / 60 % | 48 W | **52 W** | 27 W |
| Cool room, 18 °C / 60 % | 44 W | 50 W | 25 W |
| Typical room, 20 °C / 55 % | 36 W | 44 W | 20 W |
| Warm room, 22 °C / 55 % | 25 W | 43 W | 19 W |
| Summer room, 26 °C / 65 % | off | 24 W | off |

A bare box needs about 1.4–1.7× these numbers (P2: 87 W in a 16 °C room).

### 3.5 Heater choice: amps vs temperature
- **Lift:** how many °C above the room the box can hold.
- **Basis:** phase P2, with the power supply sagging 5 % (power drops about 10 %).

| Heater | Watts | Heater amps | Whole box | Insulated: holds 28 °C down to | Insulated: in a 16 °C room the box sits at | Bare: holds 28 °C down to |
|---|---|---|---|---|---|---|
| 3 × 15 Ω | 29 W | 2.4 A | 2.6 A | 25 °C room | 19 °C | 26 °C |
| **4 × 15 Ω** ✔ | **38 W** | **3.2 A** | **3.4 A** | **22.6 °C room** | **21.4 °C** | 25 °C |
| 3 × 10 Ω | 43 W | 3.6 A | 3.8 A | 21 °C room | 23 °C | 24 °C |
| 4 × 10 Ω | 58 W | 4.8 A | 5.0 A | 18 °C room | 26 °C | 22 °C |

**Recommendation: 4 × 15 Ω 50 W resistors in parallel = 38 W**, on a **12 V 5 A** brick (69 % load), with the foam.
- In a typical 20–22 °C house it holds the full recipe, or comes within a degree of it.
- In a cold winter room it runs about 21 °C, so drying takes longer but is still fine. Traditional biltong is dried in cool air.
- **Upgrade path:** if winters prove too slow, swap the four resistors for 10 Ω ones (58 W) and use a 12 V 6.67 A brick. Nothing else changes.

### 3.6 The heater plate
- **Why resistors:** aluminium-housed power resistors on an aluminium plate give exact power (P = V²/R), with no switch-on current surge.
  - A low-temperature PTC heater was rejected: it only gives its rated power with fast air through its fins, and this box's gentle airflow would starve it.
- **Load:** each resistor carries 9.6 W of its 50 W rating, about 20 %. The four are spread across the plate, so heat rises across the box rather than in one hot column.
- **Plate temperature at full power:**

| Plate | Temperature |
|---|---|
| **200 mm** square, 38 W | **about 62 °C** ✔ |
| 150 mm square | 88 °C: too hot |

**Building it (about an hour; no special tools):**
1. Mark 4 resistor spots on the plate, spread out, one in each quarter. Drill 2 × 3.2 mm holes per resistor through their mounting tabs.
2. Put a smear of heat paste under each resistor. Bolt it down with M3 screws and nuts.
3. Bolt the 75 °C KSD301 to the middle of the plate the same way.
4. Wire the resistors in **parallel**:
   - one 18 AWG wire links the first tab of all four (the +12 V side, which comes through the cut-offs)
   - another links the second tab of all four (the side to the MOSFET)
   - use crimp ring terminals or solder, with heat-shrink over every joint
5. Bolt 4 × 25 mm metal stand-offs to the plate's corners, and screw the stand-offs to the floor over a sheet of foil.
6. **Bench test before it goes in the box** (step 6):
   - measure the plate temperature at 100 %
   - check the 75 °C cut-off trips: wrap the plate in a towel briefly, while watching it

**Or use a ready-made pad instead of resistors:** a **12 V silicone heating pad** (about 40 W, around 100 × 150 mm, self-adhesive), stuck to the same 200 mm plate.
- **Less work:** no drilling and only 2 wires.
- **The catch:** marketplace wattage claims are loose. Check that its resistance is about 3.6 Ω, since 12² ÷ 3.6 = 40 W. The adhesive also ages with heat.
- **The plate and both cut-offs are still needed either way.**

**Either way you can't skip the plate.** It spreads the heat so nothing gets hot enough to scorch drips. It also carries the 75 °C cut-off, and holds everything up off the wood.

### 3.7 Safety
- **The worst failure:** the MOSFET fails short (stuck on) and the code is dead. In a 26 °C room the insulated box then settles at **49 °C**. Insulation makes this worse, so:

| Layer | Trips at | Resets |
|---|---|---|
| Software: fan, door, sensor and 35 °C checks, plus a "heater stuck" alarm | — | — |
| KSD301 **45 °C** NC, box air, under the roof | Stops the stuck-on case above | Automatically |
| KSD301 **75 °C** NC, on the heater plate (normal maximum about 62 °C) | Plate overheating | Automatically |
| **5 A** blade fuse at the power supply | Short circuit | Replace it |
| The power supply's own current limit | Overload | Automatically |

- **KSD301:** a cheap bimetal switch that snaps open at a set temperature.
- **NC (normally closed):** it conducts until it trips.
- **Wiring:** both KSD301s sit in series with the heater.
- **Dropped from v2:** the one-shot thermal fuse. The plate can't reach dangerous temperatures at 38 W.

### 3.8 Control
- **Output:** time-proportioning over a 2-second window. The heater is on for "duty %" of each window.
- **Controller:** PI with anti-windup.
  - **PI (proportional-integral):** pushes harder the further off target it is, and slowly builds up a correction for any lasting error.
  - **Anti-windup:** stops that build-up while the heater is already at 100 %.
- **Feed-forward from the fan:** when the fan speeds up, the controller adds heat straight away, before the temperature has a chance to drop.
- **Fan cap:** on damp days the fan is capped at 10 m³/h. Temperature beats humidity (Control sanity rule 3).

---

## 4. Fan
- **Need:** at most 10 m³/h. With SF 1.5, that's **15 m³/h**.
- **Arctic P8 PWM PST:** about **33 m³/h** through the screens and slots. That's **2.2×** what's needed, at about 1 W. ✔
- **Why 80 mm:** a bigger fan isn't needed. The job is a gentle exchange of air, not a gale.
- **Air speed past the meat:** about 0.03–0.1 m/s, the same as the boxes on the market.
- **If batches dry unevenly** (more than about 3 °C between the top and bottom in the step-11 test), add a small inside stir fan later ([ROADMAP.md](../ROADMAP.md)).

---

## 5. Scale: one bar load cell
- **Weigh the rack, not the box.** Under-box weighing on 4 × 50 kg cells drifts about **100 g per 10 °C**. It also counts drips sitting in the tray, and needs four matched cells. That's too poor when the meat only loses about 1.3 kg.
- **Mounting: an upside-down kitchen scale.** Use **one straight bar load cell, 20 kg, 4-wire** (Core Electronics CE08687, $6.55).
  - Screw it to a hardwood block under the roof with the two screws at its fixed end.
  - **Bolt a 20 × 20 × 1.6 mm aluminium square tube, about 370 mm long, by its centre** to the free end. This is the hanger bar.
  - Cut a **20 mm square notch** in the top of each of the rack's two plywood end plates. The rack drops onto the ends of the hanger bar.
  - Because the tube is square and the notch is square, **the rack can't tip either way**, however unevenly it's loaded.
  - **That's the whole scale.** The 4 wires go straight up through the roof to the HX711, about 10 cm away.
- **Why one point can carry an uneven rack:** these bar cells are **"single-point" cells**. The two holes form a parallelogram that bends the same way wherever the load sits. It's exactly why a kitchen scale reads right whether the bowl is in the middle or at the edge.
- **The swing alternative (rejected):** hanging the rack on a wire bridle from one point would self-level only when it's loaded evenly. One missing end strip tips it about 5°. One-side-only loading tips it about 30°, the S-hooks slide down the rods, and the strips touch.
- **Bonus: errors cancel.** "% lost" is a ratio (weight now ÷ weight at the start). A constant sensitivity error, like strips hung slightly off-centre, cancels out. Only **zero drift** (the reading creeping with temperature) matters, and the single cell has 10× less of it.
- **Loading habit:** lift the rack out, **hook the strips on at the bench**, then set it back on the hanger bar.
  - Pushing on a rack corner inside the box twists the cell: a 5 kg push is 8.8 Nm, against 2.4 Nm from the worst lopsided load.
- **Load:** rack + hanger bar about 1.1 kg + 12 big strips 5.7 kg = 6.8 kg. **× 2** for rough handling = **13.6 kg**.

| Cell | Noise | Zero drift | Overload SF (safe 150 %) |
|---|---|---|---|
| Bar 10 kg | 0.18 g | 5 g / 10 °C | **1.1: too little margin** |
| **Bar 20 kg** ✔ | 0.36 g | 10 g / 10 °C | **2.2** |
| 4 × 50 kg under the box ✘ | 3.6 g | 100 g / 10 °C | — |

**One cell vs four, in what you'd actually notice.** Assume a 5 °C swing. Near the end, the meat only loses about 8 g/h, so every gram of error is about 7 minutes of finishing early or late:

| Scale | Error on "done" | Finishes early or late by |
|---|---|---|
| **One 20 kg bar cell, rack only** ✔ | ±0.2 points | **about ±40 min** |
| 4 × 50 kg under the box | ±2 points | about ±6 h |
| 4 × 50 kg, plus drips sitting in the tray | ±6 points | about ±19 h |

**The trade-off:** four cells under the box *are* easier to fit (the box just sits on them). But they're 10× worse on accuracy, and an accurate "done" is the whole point of this box.
- **Airflow:** the fan's updraft is negligible (under 0.03 g).
- **Mounting rule:** the bar must bend freely. Only its fixed end touches the block, and the free end has a 2–3 mm air gap under the roof.

---

## 6. Structure checks
**Yield** is the stress at which metal bends permanently. Plywood is rated by its breaking strength instead.

| Part | Load case | Deflection | Stress | SF |
|---|---|---|---|---|
| Rod 6 mm 304 stainless, 347 mm span | 4 big strips (1.9 kg) | 0.83 mm | 38 MPa | 5.4 |
| **Rod 8 mm 304 stainless** ✔ | 4 big strips | 0.26 mm | 16 MPa | **12.7** |
| **Roof, 12 mm ply** (200 mm-wide strip) | 13.6 kg at mid-span | 0.9 mm | 3.0 MPa | **10.1** |
| **Hanger bar, 20 × 20 × 1.6 aluminium tube** (185 mm arms) | 6.8 kg at each end | 0.3 mm | 18 MPa | **8.1** |

---

## 7. Power
| | |
|---|---|
| Heater | 38.4 W, 3.20 A |
| Fan + ESP32 + HX711 + LEDs | about 0.23 A |
| **Total** | **3.43 A** |
| Power supply | **12 V 5 A, RCM-marked**, enclosed, branded (69 % load) |
| Fuse | **5 A** blade |
| Heater wire | 18 AWG |
| MOSFET (AOD4184 module, 3.3 V gate, about 15–25 mΩ) | 0.15–0.26 W: runs cool, no heatsink |

- **RCM mark:** the Australian electrical-safety approval tick. Avoid no-name bricks.
- **mΩ:** milliohms, the MOSFET's resistance when it's switched on.

---

## 8. Check after the first batches
1. **Real drying rates:** read them from the log's `weight_g` column, put them into `PHASES`, and re-run.
2. **Top-to-bottom temperature spread:** measure it in step 11 by moving the sensor.
3. **The real UA:** heater watts ÷ (box − room temperature) on a steady night.
4. **Plate temperature at full power:** check it in step 6, on the bench.

---

### Sources
- Strip sizes: [Kalahari: best cuts](https://kalahari.net.au/choosing-the-right-meat-best-cuts-for-perfect-biltong/), [Something From Home recipe](https://www.somethingfromhome.co.nz/blogs/living-in-new-zealand/biltong-recipe), [The DIY Life](https://www.the-diy-life.com/traditional-biltong)
- Machines: [Butcherquip BCA0001](https://www.kwcommercial.com.au/?p=40237), [BCA1001 brochure](https://kwcommercial.com.au/wp-content/uploads/2024/05/BCA1001-BROCHURE.pdf), [Kalahari KK16](https://kalahari.net.au/product/kk16-biltong-boss/), [40 W box listing](https://www.desertcart.co.th/products/50575713), [Biltong King](https://www.binuns.co.za/biltong-king-food-dehydrator.html)
- PTC needs forced air: [Printables PTC fan adapter](https://www.printables.com/model/488530-fan-adapter-for-ptc-heater-element-12v50w)
- Load cells: [Hackaday 50 kg cell tests](https://hackaday.io/project/182680), [bogde/hx711 #51](https://github.com/bogde/hx711/issues/51), [Core Electronics 10 kg bar with hook](https://core-electronics.com.au/load-cell-10kg-straight-bar-with-hook-hx711.html.md)
- Fan: [Arctic P8 PWM spec sheet](https://www.arctic.de/media/72/df/09/1655210001/Spec_Sheet_P8_PWM_EN.pdf)
- Plywood conductivity: [J. Wood Science](https://jwoodscience.springeropen.com/articles/10.1007/s10086-005-0720-0)
