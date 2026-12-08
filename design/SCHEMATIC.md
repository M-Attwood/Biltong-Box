# Wiring schematic — pin maps and the display choice

**Date:** 2026-11-11. **Drawing:** [SCHEMATIC.svg](SCHEMATIC.svg) (2 sheets on one page: power/heater, MCU/peripherals).
**Configuration drawn:** v5 as built — 12 V 10 A supply, 2 × 30 W pads on an HW-517 MOSFET, **no relay, no thermal cut-off**, 10 kg load cell, SHT41, plus a new 0.96" OLED. Where this differs from [FINAL_BUILD.md](FINAL_BUILD.md), this file wins.

The pin map is unchanged from [PLAN.md](../PLAN.md) §7 / `firmware/include/pins.h`. The OLED shares the existing I²C pins, so no new GPIO is used.

## Reference designators

| Ref | Part | Source |
|---|---|---|
| PS1 | SHNITPWR 12 V 10 A AC/DC adapter (RCM mark to be checked) | Amazon AU |
| J1 | XT30 pair, 25 A. J1A female on the supply lead, J1B male on the box | Core CE09702 / CE09703 |
| F1 | 10 A push-button resettable breaker in +12V, right after J1 (first drawn as a blade fuse) | |
| X1, X2 | WAGO 221-415 5-way lever connectors: +12V bus, GND bus | Core WG-221-415 |
| U1 | FireBeetle 2 ESP32-E (DFR0654) | owned |
| U2 | DFRobot DC-DC buck 7–24 V → 5 V 4 A (DFR0831) | Core |
| U3 | HW-517 MOSFET module, 2 × AOD4184, low-side, 10 A / 30 V (CE09733) | Core |
| U4 | Makerverse load-cell amplifier, HX710 (CE08248) | Core |
| U5 | Adafruit SHT41 temp/RH, I²C 0x44 (ADA5776) | Core |
| **U6** | **0.91" OLED SSD1306, 128 × 32, I²C 0x3C**, mounted upright (the 0.96" CE09437 below was the first pick; same bus and address) | generic |
| LC1 | 10 kg bar load cell (CE08686) | Core |
| HTR1, HTR2 | Yieidui 12 V 30 W silicone pads, 4.8 Ω each, in parallel | Amazon AU |
| M1 | **Foxconn PVA080G12Q** 80 × 80 × 25 mm brushless fan, 4-wire PWM, 12 V **0.65 A**, about 900–4,600 rpm, about 60 CFM (replaces the planned Arctic P8 PWM PST) | owned |
| S1 | Reed switch module (kit), on-board 10 kΩ pull-up | owned |
| SW1 | Momentary push button (kit) | owned |
| D1–D6, R1–R6 | 5 mm LEDs + 330 Ω | owned / Core |
| R7 | 10 kΩ pull-down on HEATER_EN, **fitted across U3's Signal+ / Signal− pins at the module** (moved 2026-11-17), so the heater stays OFF even if the GPIO18 jumper comes loose | owned |
| R8 | **4.7 kΩ** pull-up, GPIO35 → +3V3 (was 10 kΩ; changed 2026-11-16) | owned |
| C1 | **100 nF (104) ceramic**, GPIO35 → GND: tach noise filter (added 2026-11-16) | owned |
| R9 | **10 kΩ** pull-up, GPIO34 (HX_DOUT) → +3V3 (added 2026-11-20). If the Dout wire comes off, the pin reads HIGH ("never ready") and the firmware reports the scale MISSING. Without it, GPIO34 floats and gives random readings | owned (the old 10 kΩ R8 is fine) |

## Nets

| Net | Kind | Carried by | Current |
|---|---|---|---|
| +12V | power | 18 AWG | about 6.0 A max (heater 5.0 + fan 0.65 + buck 0.3). Fine for the 10 A supply and breaker |
| GND | power return | 18 AWG | about 6.0 A max |
| HEATER_RTN | switched low side of the pads (sits at +12 V when the heater is OFF) | 18 AWG | 5.0 A |
| +5V | U2 output → U1 VCC | jumper | ≈ 0.3 A |
| +3V3 | U1 LDO output → U4, U5, U6, S1, R8, R9 | jumper | ≈ 50 mA |
| HEATER_EN | digital out, time-proportioned (2 s period) | jumper | — |
| FAN_PWM | PWM out, 25 kHz, 8-bit (LEDC) | jumper | — |
| FAN_TACH | digital in, open-collector, 2 pulses/rev, R8 pull-up + C1 filter (the fan's own motor driver puts ~20 kHz noise on this wire: about 8,000 rpm false readings without C1) | jumper | — |
| HX_SCK / HX_DOUT | HX710 2-wire serial (clock out / data in). R9 pull-up on HX_DOUT | jumper | — |
| SDA / SCL | I²C, 100 kHz, 3V3 | jumper | — |
| LC_E+ / LC_E− / LC_S+ / LC_S− | load-cell bridge excitation and mV signal | cell's own 4-core lead | — |
| DOOR, BTN | digital in, active-low | jumper | — |
| LED_PWR … LED_FAULT | digital out, active-high, ≈ 5 mA each | jumper | — |

## U1 FireBeetle 2 ESP32-E header

| Board label | GPIO | Net | Direction / type | Notes |
|---|---|---|---|---|
| VCC | — | +5V | power in | from U2 5V out. Unplug J1 before USB |
| 3V3 | — | +3V3 | power out | feeds U4, U5, U6, S1, R8, R9 |
| GND (×2) | — | GND | — | |
| D2 | 25 | LED_PWR | DO | green, via R1 330 Ω |
| D3 | 26 | LED_PH1 | DO | yellow, R2 |
| D6 | 14 | LED_PH2 | DO | yellow, R3 |
| D7 | 13 | LED_PH3 | DO | yellow, R4 |
| D12 | 4 | LED_DONE | DO | blue, R5 |
| D9 | 2 | LED_FAULT | DO | red, R6. Also the on-board LED. Strapping pin: keep it low-impedance to GND through the LED at boot |
| A4 | 15 | BTN | DI, internal pull-up | SW1 to GND |
| SDA | 21 | SDA | I²C | U5 0x44, U6 0x3C |
| SCL | 22 | SCL | I²C | |
| SCK | 18 | HEATER_EN | DO | U3 Signal+. R7 10 kΩ to GND |
| MOSI | 23 | FAN_PWM | PWM 25 kHz | M1 pin 4 |
| MISO | 19 | HX_SCK | DO | U4 Sclk |
| A2 | 34 | HX_DOUT | DI (input-only) | U4 Dout. R9 10 kΩ to +3V3 |
| A3 | 35 | FAN_TACH | DI (input-only) | M1 pin 3. R8 4.7 kΩ to +3V3, C1 100 nF to GND |
| A0 | 36 | DOOR | DI (input-only) | S1 DO. Pull-up is on S1 |
| A1 | 39 | — | NC | spare |

Unused header pins are omitted; see the DFR0654 pinout.

## Module connector tables

**U3 HW-517 MOSFET module**

> **Silkscreen names on the user's board (back side), added 2026-11-17:**
> - Supply+ = **VIN+** and Supply− = **VIN−**
> - Load+ = **OUT+** and Load− = **OUT−**
> - Signal+ = **TRIG/PWM** and Signal− = **GND**
>
> R7 (10 kΩ) goes across TRIG/PWM and GND, in the spare holes. If the board has an "817" optocoupler, the signal GND is isolated from VIN−. That's expected; still tie it to the FireBeetle's GND.

| Terminal | Net | Wire |
|---|---|---|
| Supply+ | +12V (X1.4) | 18 AWG red |
| Supply− | GND (X2.4) | 18 AWG black |
| Load+ | +12V → HTR1/HTR2 lead 1 (bonded to Supply+ on the PCB) | 18 AWG red |
| Load− | HEATER_RTN ← HTR1/HTR2 lead 2 | 18 AWG black |
| Signal+ | HEATER_EN (GPIO18) + R7 to GND | jumper |
| Signal− | GND | jumper |

**U2 DFR0831 buck**

| Pad | Net |
|---|---|
| IN+ | +12V (X1.2) |
| IN− | GND (X2.2) |
| 5V | +5V → U1 VCC |
| − | GND → U1 GND |

> **Shared ground (added 2026-11-16).** U2's IN− and OUT− are joined inside the buck, so **U2 is the FireBeetle's link to the GND bus**. Every signal to and from the 12 V side (fan PWM/tach, heater MOSFET) depends on that link.
>
> **Bench / USB development without U2 on VCC:** run a jumper from a **U1 GND pin to X2 slot 5**, or wire U2's OUT− to U1 GND but leave its 5V off VCC.
>
> **Symptom when the link is missing:** the fan ignores speed changes, and the tach reads about 15,000 rpm (noise maxing out the 2 ms filter). Never feed U1 VCC from U2 while USB is plugged in.

**M1 Foxconn PVA080G12Q (4-wire PWM fan)**

| Pin | Wire colour (confirmed by the user, 2026-11-16) | Function | Net |
|---|---|---|---|
| 1 | Black | GND | GND (X2.3) |
| 2 | Red | +12 V | +12V (X1.3) |
| 3 | Yellow | tach (open-collector) | FAN_TACH → GPIO35, R8 to +3V3, C1 to GND |
| 4 | Blue | PWM in | FAN_PWM ← GPIO23 |

> **Fan PWM pin (measured 2026-11-16).** It idles at **4.5 V**, from the fan's internal pull-up.
> - GPIO23 drives it **push-pull 0/3.3 V**. This works (speed tracks smoothly) and keeps the ESP32 pin at or below 3.3 V. Only a few tens of µA flow back from the fan's pull-up.
> - **Don't switch GPIO23 to open-drain:** the pin would then float up to 4.5 V, above the ESP32's 3.6 V absolute maximum. If a buffer is ever wanted, use the 2N7000 (inverted PWM, `FAN_PWM_INVERTED = true`).
> - The fan overshoots once when it changes speed, even with no PWM connected. That's its own controller, not a fault.
>
> **Tach readings** after C1 + the 10 kHz sampling debounce: 20 % ≈ 1,000 rpm, 40 % ≈ 1,980, 70 % ≈ 3,210, 100 % ≈ 4,000. They're steady and match the PVA080G12Q's listed range (about 900–4,600 rpm), so the count is right.
>
> **This fan is strong** (about 60 CFM free air, against the 15 m³/h ≈ 9 CFM the box needs). In use it will mostly run at low duty, about 20–30 %. Its heavy 0.65 A motor driver is also why the tach wire was so noisy.

**U4 Makerverse HX710 amplifier**

| Terminal / pin | Net |
|---|---|
| Red / Black | LC_E+ / LC_E− (excitation) ← LC1 red / black |
| White / Green | LC_S− / LC_S+ (signal) ← LC1 white / green |
| Vcc | +3V3 |
| GND | GND |
| Dout | HX_DOUT → GPIO34, R9 10 kΩ to +3V3 |
| Sclk | HX_SCK ← GPIO19 |

**U5 SHT41 (ADA5776)** — VIN +3V3 · GND · SDA (GPIO21) · SCL (GPIO22). Address 0x44. 10 kΩ I²C pull-ups on board.

**U6 OLED (CE09437)** — VCC +3V3 · GND · SDA (GPIO21) · SCK = SCL (GPIO22). Address 0x3C.

**S1 reed module** — VCC +3V3 · GND · DO → GPIO36 (low when the magnet is near).

**X1 / X2 WAGO slots**

| Slot | X1 (+12V) | X2 (GND) |
|---|---|---|
| 1 | from F1 | from J1B pin 2 |
| 2 | U2 IN+ | U2 IN− |
| 3 | M1 pin 2 | M1 pin 1 |
| 4 | U3 Supply+ | U3 Supply− |
| 5 | spare | spare |

## The display: why a 0.96" SSD1306 OLED

| Candidate | Price | Verdict |
|---|---|---|
| **Core CE09437, 0.96" 128×64 OLED, SSD1306, I²C, pre-soldered header** | **$6.70, in stock** (checked 2026-11-11) | ✔ **Pick.** 3.3 V supply **and** 3.3 V logic, so it goes straight on the ESP32's I²C bus. Address 0x3C, no clash with the SHT41 at 0x44. Four wires, no new pins |
| Core CE09226, same display in yellow/blue | $7.11, in stock | Same electrically; cosmetic choice |
| Core CE09493, white version | $7.20, back-order | Same, slower |
| 16×2 character LCD with a PCF8574 I²C backpack | about $10 | ✘ 5 V part: the backpack's pull-ups lift SDA/SCL towards 5 V, which is out of spec for the ESP32's 3.3 V pins. It would need a level shifter |

Link: [Blue OLED I2C Display (SSD1306 with pre-soldered headers), CE09437](https://core-electronics.com.au/ssd1306-oled-white-pre-soldered.html).

**I²C bus check:** two devices (0x44, 0x3C), 100 kHz, pull-ups already on U5 (10 kΩ) and on the OLED module; do not add more. Keep the OLED and sensor leads under about 50 cm.

## Safety status (as drawn)

No relay and no thermal cut-off are fitted. Protection is F1 (short circuit), R7 (heater off through boot), and software (fan check, 35 °C ceiling, "heater stuck" alarm, watchdog). The high-heat time limits listed here before were removed in v1.2.0: batch 1 showed they starved the heating. A stuck-on heater in an uninsulated wooden box tops out at about 39 °C on a hot day. **Fit a 45 °C NC cut-off (switching U3 Signal+ or a relay coil) before insulating the box.**
