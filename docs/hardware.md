# Hardware

The full detail is in [design/SCHEMATIC.md](../design/SCHEMATIC.md) (every part, net and pin) and [design/FINAL_BUILD.md](../design/FINAL_BUILD.md) (the box, step by step).

## Box 1

- **Enclosure:** a 100 L storage tub, with a hook board for 12 strips hanging from the load cell.
- **Airflow:** an 80 mm fan exhausts through the lid. Air comes in through two screened intakes next to the heater.
- **Electronics:** in their own box on the outside.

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
