# Simple Build (v4): storage-tub biltong box

**Date:** 2026-11-09. **Status:** proposed. It replaces the plywood box in [PLAN.md](../PLAN.md) §2 once agreed.

**Goal:** a DIY build from shop-bought and kitchen parts, with **the same accuracy** as the plywood design.
- **Tools:** a drill, an 80 mm hole saw, a screwdriver, and a soldering iron (or crimps) for the electronics.
- **Time:** about one afternoon for the box.

---

## Why accuracy doesn't change
Accuracy comes from **what is measured**, not from the box:

| What decides accuracy | Plywood v3 | Tub v4 |
|---|---|---|
| **Weight:** one 20 kg bar load cell weighing only the rack + meat | ✔ | ✔ (same cell, same HX711) |
| **Drips aren't weighed:** they fall into a tray that isn't on the scale | ✔ | ✔ (a baking tray on the floor) |
| **The rack can't tip** | Square tube in notched plates | A cooling rack **clamped** to the cell: rigid by itself |
| **Temperature/humidity:** SHT31 | ✔ | ✔ |
| "Done" error | ±0.2 points (about ±40 min) | **The same** |

**The one thing you give up is speed in a cold room, not accuracy.** The thin plastic tub isn't insulated, so a 40 W pad warms it about **3 °C above the room** instead of reaching 28 °C.
- In a 20 °C room the box sits about 23 °C, at roughly 46 % RH. That's good drying air, and about what store-bought biltong boxes manage.
- Winter batches simply take longer. The box still stops at the right weight.

---

## Parts list (almost all off the shelf)

### Box and meat (kitchen, Kmart, Bunnings)
| Part | Notes | Approx. AUD |
|---|---|---|
| **Plastic storage tub with a clip-on lid**, opaque, about 80 L | Stood on its end, the lid becomes the front door. **Inside it must measure at least 60 cm long × 38 cm wide × 30 cm deep** (measure in the shop) | $20–35 |
| **Cake cooling rack**, chrome or stainless | About 4 cm smaller than the tub's inside in both directions, so the meat clears the walls by 2 cm. The grid stops the hooks sliding | $5 |
| **12 stainless S-hooks** | Strips hang anywhere on the grid | $8 |
| **Baking tray** (or the tub floor lined with baking paper) | Sits on the floor and catches drips | kitchen |
| Pine batten, about 42 × 19 mm, cut to the tub's inside width | Carries the load cell across the top | $5 |
| 2 × M6 bolts, nuts, big washers | Bolt the batten through the tub walls | $4 |
| 2 × steel **P-clips** (saddle clamps) + M5 screws | Clamp the cooling-rack wires to the load cell's free end | $4 |
| **80 mm hole saw** | The one special tool | $15 |

### Air (PC shop or Core Electronics)
| Part | Notes | Approx. AUD |
|---|---|---|
| Arctic P8 PWM PST, 80 mm | Exhaust, in the top | $12 |
| 3 × **80 mm magnetic fan filters** (mesh) | One on the fan and one on each intake hole. They keep flies out | $3–5 each |

### Heat (eBay / AliExpress / Bunnings)
| Part | Notes | Approx. AUD |
|---|---|---|
| **12 V 40 W silicone heater pad**, about 100 × 150 mm, self-adhesive | **Buy one listed as "12 V 40 W" with a stated resistance of about 3.6 Ω** (12² ÷ 3.6 = 40 W). With no multimeter, check it on the bench in step 6: the 5 A fuse must hold, and the sheet should settle at about 60 °C at full power. Pads sold "with a built-in thermostat" (about 60–70 °C) save you the next part | $10–15 |
| Aluminium sheet, about 200 × 300 mm (or an old flat aluminium baking sheet) | Spreads the heat so the pad runs at about 59 °C | $8 |
| KSD301 **70 °C** normally-closed cut-off | Only if the pad has no built-in thermostat. Tape it onto the sheet next to the pad | $2 |
| Aluminium foil tape | Holds the cut-off on, and covers the pad's edges | $8 |

### Electronics (as already planned, plus a box)
| Part | Notes |
|---|---|
| 20 kg bar load cell (Core Electronics CE08687, $6.55) + HX711 ($3) | |
| SHT31 probe (mesh cover) | Pokes in through a small hole near the fan |
| MOSFET module, 12 V→5 V buck, LEDs, button, 10 kΩ resistors | Already on the list |
| **12 V 5 A plug pack, RCM-marked** + DC socket | The whole box draws 3.4 A |
| Inline blade-fuse holder + 5 A fuse | |
| **ABS project box** (Jaycar), about 130 × 70 × 45 mm + 2 cable glands | Sits on top of the tub. LEDs and button in its lid |

### No longer needed
Plywood, foam board, hinges, the door seal, the magnetic catch, tray runners, the hanger tube, notched end plates, stainless rods, power resistors, stand-offs, and the second (45 °C) cut-off.

---

## Build steps
1. **Check the fit in the shop.** Stand the tub on its end with the lid facing you. The cooling rack must fit inside the top with about 2 cm to spare on every side.
2. **Fan hole:** an 80 mm hole in the **top**, towards the back. Screw the fan on top, blowing **up** and out, with a magnetic filter on it.
3. **Intake holes:** one 80 mm hole low on **each side wall**, about 5 cm above the floor. Put a magnetic filter over each one, outside.
4. **Batten:** bolt it across the inside of the top, through both side walls, with big washers so the plastic doesn't crack.
5. **Load cell:** screw its fixed end to the underside of the batten.
   - **The fixed end** is the end the wires come out of.
   - Put a washer under it as a spacer, so the bar can bend freely.
   - The arrow printed on the cell should point down, the way the meat pulls.
   - Its free end should sit over the middle of the box.
6. **Rack:** clamp the cooling rack's centre wires to the cell's free end with the two P-clips. Check it hangs level and clears every wall by about 2 cm.
7. **Heater:**
   - Stick the pad onto the aluminium sheet.
   - Tape the 70 °C cut-off beside it with foil tape (if needed).
   - Screw the sheet to the **lower back wall**, using nuts as 10 mm spacers, so it sits just above the intake holes.
   - Keep it at the back, out from under the strips, so drips fall past it.
8. **Drip tray:** a baking tray on the floor.
9. **Electronics:**
   - Stick or screw the project box on top.
   - Drill one small hole through the top under it, with a grommet. All the wires go through it: load cell, sensor, heater pair.
   - Wire it to the pin map in PLAN.md §7.
10. **Load the meat:** unclip the lid, hook the strips onto the grid, and clip the lid back on. The door switch (reed + magnet) goes on the lid edge and the tub rim.

---

## The numbers
**UA** (heat lost per °C of difference between box and room) and **lift** (how far above the room the box can hold) are worked out the same way as in [DESIGN_CALCS.md](DESIGN_CALCS.md):

| | Bare tub, 40 W pad ✔ | Bare tub, 60 W pad | Tub + foil bubble wrap, 40 W |
|---|---|---|---|
| UA | 5.0 W/K | 5.0 W/K | 2.6 W/K |
| Lift above the room (main drying) | **+3 °C** | +5.6 °C | +4.6 °C |
| Supply | **12 V 5 A** | 12 V 6.67 A | 12 V 5 A |
| **Stuck-on heater, 26 °C room** | **34 °C: safe with no extra cut-off** | 38 °C | 41 °C: add the 45 °C air cut-off |
| Pad temperature at full power | about 59 °C | about 70 °C | about 59 °C |

**Unchanged from DESIGN_CALCS.md:**
- **Load cell:** 20 kg, ±0.2 points, overload SF 2.2.
- **Fan:** about 28 m³/h through the filters, against 15 m³/h needed.
- **Hooks:** 12 strips, 2.5–3 kg.

### Safety, simplified
1. **Software:** heater off unless the fan spins, the lid is on, the sensor is OK and the air is below 35 °C, plus the "heater stuck" alarm.
2. **The pad's 70 °C cut-off** (built-in or taped on).
3. **5 A fuse,** plus the plug pack's own limit.
4. **Why the 45 °C air cut-off isn't needed:** the bare tub physically can't get above about 34 °C even if everything else fails. **Wrapping the tub changes that**, so add the 45 °C cut-off if you insulate it.

### Firmware impact (small)
The phase targets become "as warm as the heater can manage, never above 35 °C", with the fan holding the humidity range. "Done" still comes from the scale. Nothing already written changes, apart from renaming lid → door.
