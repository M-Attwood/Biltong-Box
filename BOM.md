# Bill of materials: box 1

Everything that went into **box 1** of Droog as it stands today (firmware 1.2.0): the electronics, the box, the tools and the running cost. Box 2 will change some of this ([below](#6-what-box-2-will-change)).

<p align="center">
  <img src="docs/images/box1/box1-inside.jpg" alt="Inside the chamber: the 10 kg load cell and hook board at the top, the two heater pads low on the side walls" width="33%">
  &nbsp;
  <img src="docs/images/box1/box1-electronics.jpg" alt="The electronics on top of the tub: the FireBeetle ESP32 on a breadboard, the status LEDs, the OLED, the load-cell amplifier and the 80 mm fan" width="59%">
</p>

## Cost at a glance

| | Cost | Notes |
|---|---|---|
| Electronics | **$133.20** | parts I already owned: the FireBeetle, the sensor-kit parts and the breadboard |
| Box and mechanical | **$96.15** | plus the Tactix 80 L tub (price to add) |
| Miscellaneous | **$25.00** | a lump sum for the rest: the 10 A breaker, the meat hooks, the base board, the door pins and small bits |
| **Parts in total** | **$254.35** | plus the tub and the parts I already owned |
| Tools, if you don't own them | $15.96 | plus a drill, a soldering iron and a multimeter |
| **Running cost** | about **$0.80 of power per batch** | batch 1's heater used 2.6 kWh ([findings](test_logs/batch_0005_findings.md)) |

**How to read the prices:**
- All prices are **AUD including GST**, read from each store's product page:
  - Core Electronics and Bunnings on **9 Nov 2026** (the order list in [FINAL_BUILD.md](design/FINAL_BUILD.md) §6–7)
  - the XT30 and WAGO connectors on **8 Dec 2026**
- The 12 V supply, the heater pads, the fan, the OLED and the miscellaneous lump sum are **what I paid**.
- **owned:** a part I already had, so it wasn't bought for this build.
- **misc:** paid for inside the miscellaneous $25.
- **†:** bought for this build, price still to add.
- Prices change, so check them on the day you order.

---

## 1. Electronics

`Ref` is the part's label on the [wiring schematic](design/SCHEMATIC.md), which has every net and pin.

### Control and sensing

| Ref | Qty | Part | From | Each | Line | Job |
|---|---|---|---|---|---|---|
| U1 | 1 | DFRobot **FireBeetle 2 ESP32-E (N16R2)**: dual-core ESP32, Wi-Fi, 16 MB flash, 2 MB PSRAM | DFRobot DFR0654 | owned | | The controller: runs all the firmware |
| U5 | 1 | Adafruit **SHT41** temperature and humidity breakout, I²C 0x44 | Core ADA5776 | $10.50 | $10.50 | Measures the air on its way out, CRC-checked |
| LC1 | 1 | **10 kg** aluminium bar load cell | Core CE08686 | $5.85 | $5.85 | Weighs the hook board and the meat |
| U4 | 1 | Makerverse load cell amplifier, **HX710** 24-bit ADC | Core CE08248 | $3.05 | $3.05 | Reads the load cell (a sale price; normally $4.35) |
| U6 | 1 | **0.91″ OLED**, SSD1306, 128 × 32, I²C 0x3C | generic module | $5.00 | $5.00 | The box's screen, mounted upright |
| S1 | 1 | Reed switch module and magnet | 37-in-1 sensor kit | owned | | The door switch |
| SW1 | 1 | Momentary push button | 37-in-1 sensor kit | owned | | The one button: profile, start, menus |
| D1–D6 | 6 | 5 mm LEDs: green, 3 × yellow, blue, red | Core CE05103 (100 pack) | $2.80 a pack | $2.80 | Power, the three phases, done, fault |
| R1–R9 | 9 | Resistors, ¼ W: 6 × 330 Ω, 2 × 10 kΩ, 1 × 4.7 kΩ | Core CE05092 (600 pack) | $2.95 a pack | $2.95 | LED current limits; the heater pull-down; the HX710 DOUT and fan tach pull-ups |
| C1 | 1 | 100 nF ceramic capacitor | | owned | | Filters the fan's tach noise, with the 4.7 kΩ |
| | 1 | Full-size breadboard and jumper wires | | owned | | Box 1's control board (box 2 gets a soldered one) |

### Power, heat and air

| Ref | Qty | Part | From | Each | Line | Job |
|---|---|---|---|---|---|---|
| PS1 | 1 | **12 V 10 A** (120 W) AC/DC adapter, SHNITPWR | Amazon AU | $30.00 | $30.00 | The only mains part. The box draws about 6 A at most |
| J1 | 1 + 1 | **XT30** connectors, male and female, 25 A | Core CE09703, CE09702 | $0.40, $0.64 | $1.04 | Power in. Unplug it before plugging in USB |
| F1 | 1 | **10 A** push-button resettable circuit breaker | | misc | | Short-circuit protection, right after J1 |
| X1, X2 | 2 | WAGO 221-415 5-way lever connectors | Core WG-221-415 | $1.95 | $3.90 | The +12 V and GND buses |
| U2 | 1 | DFRobot DC-DC buck converter, 7–24 V to 5 V 4 A | Core DFR0831 | $8.20 | $8.20 | 5 V for the ESP32, and its ground link to the 12 V side |
| U3 | 1 | MOSFET power switch module (HW-517), 2 × AOD4184, 10 A 30 V | Core CE09733 | $1.35 | $1.35 | Switches the heater on the low side, on a 2 s time-proportioned window |
| HTR1, HTR2 | 2 | **12 V 30 W silicone heater pads**, 4.8 Ω each, Yieidui | Amazon AU | $12.50 | $25.00 | 60 W of heat: wired in parallel, they draw 5 A |
| M1 | 1 | **Foxconn PVA080G12Q** 80 mm 4-wire PWM fan, 12 V 0.65 A | | $23.00 | $23.00 | Pulls the air up and out. Its speed is measured, so a stall is caught |
| | 2 | 18 AWG silicone wire, 1 m red and 1 m black a pack | Core FIT0585 | $5.28 | $10.56 | The 12 V, GND and heater wiring (about 6 A) |
| | | **Electronics** | | | **$133.20** | |

---

## 2. Box and mechanical

Bunnings item numbers where known. The step-by-step build and the bolt rules for the load cell are in [FINAL_BUILD.md](design/FINAL_BUILD.md) §9.

| Qty | Part | Bunnings I/N | Each | Line | Job |
|---|---|---|---|---|---|
| 1 | **Tactix 80 L heavy-duty storage box**, black | | † | | The drying chamber, stood on its end. Its lid is the door |
| 1 | 235 × 19 mm DAR pine, 1.2 m | 8401501 | $25.81 | $25.81 | The hook board |
| 1 | 42 × 19 mm DAR pine, 1.2 m | 8401487 | $5.02 | $5.02 | The top batten, fitted on edge for stiffness |
| 1 | Jumbuck foil trays, 325 × 262 mm, 20 pack | 1132857 | $12.98 | $12.98 | The drip tray, a fresh one each batch. Not weighed |
| 1 | Permastik adhesive fly-screen patches, 3 pack | 0057159 | $6.78 | $6.78 | Over the 2 air intakes and the fan hole |
| 1 | M4 × 30 stainless bolts and nuts, 12 pack | 0247305 | $5.26 | $5.26 | The load cell's M4 end |
| 1 | M4 × 40 stainless bolts and nuts, 6 pack | 0087631 | $5.75 | $5.75 | The fan |
| 1 | M5 × 35 316 stainless bolts and nuts, 4 pack | 2310749 | $5.70 | $5.70 | The load cell's M5 end |
| 1 | M5 stainless nuts, 12 pack | 0130529 | $3.36 | $3.36 | Spacer nuts at the load cell |
| 1 | M4 stainless nuts, 12 pack | 0130528 | $2.98 | $2.98 | Spacer nuts at the load cell |
| 1 | M4 stainless flat washers, 12 pack | 0130531 | $2.33 | $2.33 | Under heads and nuts on the plastic |
| 1 | M5 stainless flat washers, 12 pack | 0130532 | $2.46 | $2.46 | Under heads on the pine |
| 1 | 8G × 30 stainless countersunk screws, 8 pack | 2420101 | $5.00 | $5.00 | The batten's ends, through the side walls |
| 1 | Cable ties, 100 × 2.5 mm, 100 pack | 4431099 | $2.95 | $2.95 | Wire routing |
| 1 | Scotch-Mount extreme double-sided mounting strips | 3950483 | $9.77 | $9.77 | The reed switch and its magnet |
| up to 12 | Screw-in hooks under the hook board, each with an S-hook through a strip | | misc | | The meat hooks: 4 across, 3 deep |
| 1 | Base board, about 600 × 450 mm | | misc | | Under the tub's bottom end |
| 2 | Bent steel pins with orange grips, through the lid's and the tub's clip holes | | misc | | Hold the door |
| | **Box and mechanical** | | | **$96.15** | plus the tub |

**Miscellaneous: $25.00,** a lump sum for everything marked *misc*: the 10 A breaker, the meat hooks, the base board, the door pins and the small bits bought along the way.

---

## 3. Tools

| Tool | From | Price | Used for |
|---|---|---|---|
| Craftright 5-piece downlight hole saw set (includes 72 mm) | Bunnings 0131608 | $8.98 | Three 72 mm holes: 2 intakes and the fan |
| Craftright 500 mm hand saw | Bunnings 0490022 | $6.98 | The pine cuts |
| Drill, 2.5–12.5 mm bits, a step bit | owned | | Bolt and screw holes |
| Soldering iron | owned | | Module headers and wire joins |
| Multimeter | owned | | Checking voltages and wiring, such as the fan's PWM pin idling at 4.5 V |
| USB-C cable | owned | | Flashing the FireBeetle and pulling the test logs |

---

## 4. Running cost

- **Power:** batch 1 ran for 89 h with 1.5 kg of meat. The heater used **2.6 kWh, about $0.80**, and the fan added well under 0.5 kWh ([findings](test_logs/batch_0005_findings.md)).
- **Drip tray:** one foil tray per batch, about **$0.65**.

---

## 5. Planned, then changed during the build

The order list in [FINAL_BUILD.md](design/FINAL_BUILD.md) §6–7 was written before the build. These parts changed on the way:

| Planned | Fitted on box 1 |
|---|---|
| All Set 100 L tub (750 × 520 × 380 mm) | Tactix 80 L heavy-duty box |
| 4 × 1 Ω 50 W resistors on aluminium plates (36 W) | 2 × 30 W silicone pads (60 W): about +4 to +5 °C over the room instead of +1.9 °C |
| A relay and a 70 °C thermal cut-off | Not fitted on box 1. A 40–45 °C cut-off is on box 2's list |
| Mean Well 12 V 5 A brick, 2.5 mm socket, 5 A breaker | A 12 V 10 A supply on an XT30, and a 10 A breaker |
| 20 kg load cell | 10 kg load cell |
| SHT31 probe | SHT41 breakout, with its own driver |
| Arctic P8 PWM fan | Foxconn PVA080G12Q, 12 V 0.65 A, about 60 CFM |
| Jiffy box, protoboard and cable glands | The breadboard on top of the tub, for now |
| 12 × 316 stainless ceiling hooks | Screw-in hooks with S-hooks |

---

## 6. What box 2 will change

From the [roadmap](ROADMAP.md#later-box-2-20):
- **A soldered control board** in an enclosure, instead of the breadboard and jumper wires.
- **A 40–45 °C normally-closed thermal cut-off** on the heater: a safety layer that needs no software.
- **A rigid metal load-cell mount** on a frame, with an overload stop, and the fan on rubber mounts.
- **Proper drainage:** a sloped floor or drip funnel into a drain fitting, with a water trap and a catch bottle outside.
