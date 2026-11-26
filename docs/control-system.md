# Control system

<p align="center"><img src="images/control-loops.png" alt="The control system: a PI loop on temperature, and a climate brain that moves the fan and a warm/cool shift of the aim together" width="100%"></p>

v1.2.0 rebuilt this from what batch 1's log showed ([findings](../test_logs/batch_0005_findings.md)). Each change was tried on a model of the box first ([below](#tested-before-the-box)).

## The recipe

| Phase | Air aim | Humidity band | Fan | Ends |
|---|---|---|---|---|
| Drying 1 (surface) | at least 23 °C | 50–60 % | 20–100 % | after 12 h |
| Drying 2 | 27.5 °C | 40–50 % | 20–100 % | at 80 % of the target loss |
| Finishing | 25 °C | 45–55 % | 20–100 % | at the target loss (WET 45 / MEDIUM 52 / DRY 62 %), or when drying stalls |

- **Drying 1's 23 °C is a floor.** It only heats a room colder than that. Batch 1's room was warmer, so its heater stayed off.
- **The climate controller may shift an aim** by up to ±2 °C (below). The shift never takes it outside 18–30 °C.
- **Never above 35 °C:** that's the hard over-temperature trip.
- **Without a working scale,** Drying 2 and Finishing end on time instead.
- **Every number above can be changed** on the Under the hood page, within safe ranges. Drying 1's aim can be 0, which means no heat at all.

## Temperature: a PI loop

```
error  = aim − measured                      (10 s average; aim = recipe + shift)
P      = Kp × error                           Kp = 20 % per °C
I      = I + (Kp / Ti) × error × 10 s         Ti = 15 min
heater = clamp(P + I, 0, 100 %)
```

- **It held 27.4 ± 0.2 °C in batch 1** whenever the heater had the power to.
- **Lambda tuning from the box's own physics:**
  - 60 W lifts the tub about 4.5 °C, so the gain is about 0.045 °C per %, and Kp ≈ 1 / gain.
  - The tub's time constant is about 15 min, which sets Ti.
  - The tune test measures both, and `tools/analyse_test.py` recommends new gains.
- **Anti-windup:** the integral doesn't grow further into a limit, and on its own it never exceeds the limit.
- **Bumpless control:**
  - In MANUAL the controller tracks your settings, so switching back to AUTO doesn't jump.
  - Changing Kp moves the integral by the same amount the P term changed, so the output stays where it was.
- **The heater is on/off**, so the percentage becomes on-time in a 2-second window. The pads and the air are far too slow to notice.

## Why there are no heater time limits any more

- **Up to v1.1.0, two "leaky buckets" held the heater down.** It was held at 80 % after 10 min above that, and at 60 % after 30 min above that.
- **In batch 1 they held the heater at 60 % for most of Drying 2.** The air sat 1–2.5 °C under its aim for 37 % of the batch.
- **In the model of the box, removing them alone saved 11 hours** to 45 % lost.

What still protects the box:
- the 35 °C air ceiling;
- the interlocks (sensor OK, fan proven spinning, door shut, no fault);
- the watchdog.

What's missing is a sensor on the pads themselves. A bimetal thermal cut-off on the pad plate (box 2) is the proper guard for the plastic.

## Humidity and heat, decided together

**Humidity is how full the air is of water,** compared with how much it *could* hold, and warm air can hold more. So two things lower it:
- **more air:** swaps the box's damp air for room air;
- **more heat:** the same water in warmer air is a lower %.

But more air also carries heat out. In batch 1 (a 60 W heater in a ~22.5 °C room), the heater couldn't even hold its aim, and the fan barely moved the water in the air:
- at 71 h the fan dropped from 50 % to 22 %, and the water stayed at 13.6 g/m³;
- more air there only made the box colder, not drier.

So once every 2 minutes the controller makes **one** move, with the heater in mind:

| Humidity | In this order |
|---|---|
| **too damp** | 1. **the heater has room to spare** → aim 0.5 °C warmer (up to +2 °C) |
| | 2. **the heater is flat out** (2-min average ≥ 95 %) and the air is below its aim → **less air** ("heat first"), and a *heat cap* stops the fan climbing back until the heater has room again. **Checked:** if the next look finds it damper than before the step, the step is undone and heat-first rests 30 min. |
| | 3. otherwise → **more air**; while it keeps climbing the step doubles (2 → 4 → 8 → 16 %) |
| **too dry** | 1. take back any warm shift  2. **less air**, and a **dry cap** until the humidity is back over the band's middle (fast, dry air is what case-hardens)  3. at the minimum fan → aim 0.5 °C **cooler** (down to −2 °C) |
| **in the band** | hold; a shift drifts back to 0 from the safe side |

## Tested before the box

<p align="center"><img src="images/controller_sim.png" alt="Simulated batch in batch 1's room: v1.0, no limits, and v1.2" width="100%"></p>

`firmware/tools/climate_sim.py` runs whole batches on a model of the box:
- **Heat:** pads, air and heavy parts, calibrated on the quick test and batch 1.
- **Water:** the box air's water budget.
- **Meat:** a surface limit early and an inside limit later. Fed batch 1's real air, it reproduces batch 1's weight to **4.5 g rms** over 88 h.

The fan's real airflow isn't known, so every room runs with a *weak* and a *strong* fan. Each controller is a line-for-line copy of the firmware's.

| Controller | Hours to 45 % lost, averaged over 4 rooms × 2 fans |
|---|---|
| v1.0 (batch 1) | 104.5 |
| v1.1: no fan ceilings | 101.7 |
| heater time limits removed | 93.7 |
| **v1.2** | **84.8** |

- **The trial-and-error alternative** ("perturb and observe" fan) did no better on average and was worse in the batch-1 room.
- **Drying 1 with no heat** was slower in cooler rooms, so the 23 °C floor stays.
- **Robust:** halving or doubling the uncertain physics (water buffering, heavy parts, pad lag) barely changes the results, and nothing oscillates.
- **In dry rooms the cool shift cut the time below the band** (case-hardening risk) by a third or more.

## Warnings and notices

Each one means a controller has nothing left to give and the reading still isn't where it should be. They're judged on the averages and raised with time hysteresis.

**Notices** are worth knowing but there's nothing to fix:
- said once on the phone;
- listed on the screen and dashboard;
- the OLED doesn't jump to them.

| Name | Raised when |
|---|---|
| TEMP_LOW | the heater is flat out, the fan is at its minimum, and the air is still more than 1 °C below the aim |
| TEMP_HIGH | the heater is off and the air is still more than 2 °C above the aim (not in Drying 1: its aim is a floor) |
| AIR_DAMP *(notice)* | too damp, the fan can't usefully do more, and no more warmth can be added. Was RH_HIGH, which was on 96 % of batch 1 |
| RH_LOW | too dry with the fan at its minimum and the aim shifted as cool as it goes |
| MOULD_RISK | the humidity has been over 80 % for 2 hours |
| GOAL_HIGH *(notice)* | the drying curve heads for less than the target (below) |

## Weight and "done"

- **The two-press start:**
  1. An empty-rack zero, taken once the reading is still.
  2. A start weight, again only once it's still. "Still" means 3 × 20 s averages agreeing within 2 g.
- **During the batch:**
  - a median of each minute's 60 readings
  - jump detection: a step that holds is a strip falling, not drying
  - a drift clamp: meat loses at most about 2.5 % an hour
  - temperature compensation: −5.1 g/°C, measured on the box
- **Meat taken off or hung on (v1.2.0):** a step of 30 g or more that stays can't be drying.
  - **Taken off:** the start weight is scaled by after/before, so "% lost" carries on for the meat still hanging.
  - **Hung on:** its weight is added to the start weight.
  - Batch 1 shows why this matters. A strip taken off made the weighing POOR, the timed rule took over, and the box said DONE at about 45 %.
- **Every reading gets an integrity grade (G / F / P).** On POOR, time-based rules take over until the weighing recovers.
- **The drying curve (v1.2.0).** Every hour the last 24–36 hourly weights are fitted to `W = floor + A·e^(−t/τ)`: the weight heads for a floor set by the air.
  - **How:** for each of 40 time constants it's a straight-line fit, and the best one wins.
  - **When it counts:** only once the data covers most of a time constant.
  - **What it gives:** the dashboard's "done around", and **GOAL_HIGH** when the floor is under the target.
  - **Replayed on batch 1:** it raised GOAL_HIGH at 56 h ("heading for about 49 %"), 33 h before the strip was pulled.
  - **It's a forecast, not a verdict.** It needs a day of curve and wanders ±2 points, so on its own it never ends a phase.
- **Stalled:** when the curve's floor is under this phase's goal *and* the last 24 h gained less than 1.5 points (a setting; 0 = never), the phase ends there.
- **At the end,** a zero check on the empty rack measures how far the scale drifted.
