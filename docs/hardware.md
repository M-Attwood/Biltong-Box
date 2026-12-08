# Hardware

The full detail is in [design/SCHEMATIC.md](../design/SCHEMATIC.md) (every part, net and pin), [design/FINAL_BUILD.md](../design/FINAL_BUILD.md) (the box, step by step) and [BOM.md](../BOM.md) (every part, where it came from and what it cost).

## Box 1

<p align="center">
  <img src="images/box1/box1-closed.jpg" alt="Box 1 running with the door shut" width="32%">
  <img src="images/box1/box1-batch1.jpg" alt="Batch 1 hanging from the hook board under the load cell" width="32%">
  <img src="images/box1/box1-inside.jpg" alt="The empty chamber after batch 1" width="32%">
</p>

- **Enclosure:** a Tactix 80 L heavy-duty storage box stood on its end, with its lid as the door. A hook board for up to 12 strips hangs from the load cell, so only the meat and its hooks are weighed.
- **Airflow:** an 80 mm fan on top pulls the air out. Room air comes in through two screened intakes low in the side walls, beside the two heater pads.
- **Electronics:** on a breadboard on top of the tub, with the status LEDs and the OLED along the front edge. A soldered board is a box 2 job.

<p align="center"><img src="images/box1/box1-electronics.jpg" alt="The electronics on top of the tub: FireBeetle ESP32, status LEDs, OLED, HX710 amplifier and the 80 mm PWM fan" width="80%"></p>

## Power

**The supply chain:** 12 V 10 A adapter → XT30 → 10 A resettable breaker → +12 V and GND buses. From the buses:
- the heater pads: 5 A, low-side switched by the MOSFET module
- the fan: 0.65 A
- a 5 V buck for the ESP32

**Peak draw:** about 6 A.

**No mains voltage inside the box.**

## Details that mattered

| Detail | Why |
|---|---|
| **Shared ground** between the logic and 12 V sides | without it, the fan's PWM input had no reference and the tach read pure noise |
| **4.7 kΩ pull-up + 100 nF** on the tach (GPIO35) | an RC filter for the motor driver's ~20 kHz noise. The 10 kHz sampling ISR does the rest |
| **10 kΩ pull-down at the MOSFET module's input** | the heater is off whenever the ESP32 isn't driving the pin: booting, flashing, crashed, or a loose wire |
| **10 kΩ pull-up on the HX710C's DOUT** | an unplugged wire reads "never ready" and is reported as MISSING, instead of random numbers |
| PWM driven push-pull at 3.3 V, never open-drain | the fan's PWM input idles at 4.5 V, above the ESP32's 3.6 V maximum |

## Change on box 1: drain hole (after batch 1)

Batch 1 dripped a lot in phase 1. The puddle on the floor kept evaporating and held the humidity up.

```
        ┌──────────── tub ────────────┐
        │   strips hang from the scale │
        │                              │
        │__________________________o___│  ← 8–10 mm hole at the puddle's low point
   ═════╧══════════════════════════│═══╧═════  tub raised on two battens
                                   │  silicone tube
                              ┌────┴────┐
                              │ lidded  │   container in a tray: no flies, no smell
                              │ jar     │
                              └─────────┘
```

- **Drilling:** use a step bit, slowly, from the inside, with wood behind the plastic.
- **The weighing isn't affected:** the load cell weighs the hook board, not the tub.
- **Emptying:** empty and wash the container after phase 1.
- **Less drip to start with:** let the strips drip over the marinade bowl for about 30 min before hanging them.

## Known limits

- **No thermal cut-off is fitted.** In the bare tub, a heater stuck on tops out around 35 °C in a 26 °C room (39 °C in a 30 °C room). That spoils a batch but isn't a fire risk.
- **Before the tub is ever insulated,** fit a 40–45 °C normally-closed cut-off.
