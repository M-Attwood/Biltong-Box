# Control system

<p align="center"><img src="images/control-loops.png" alt="The two control loops" width="100%"></p>

## The recipe

| Phase | Air aim | Humidity band | Fan | Ends |
|---|---|---|---|---|
| Drying 1 (surface) | 23 °C | 50–60 % | 20–100 % | after 12 h |
| Drying 2 | 27.5 °C | 40–50 % | 20–100 % | at 80 % of the target loss |
| Finishing | 25 °C | 45–55 % | 20–100 % | at the target loss (WET 45 / MEDIUM 52 / DRY 62 %) |

- **Never above 35 °C:** that's the hard over-temperature trip.
- **Without a working scale,** Drying 2 and Finishing end on time instead.
- **Every number above can be changed** on the Under the hood page, within safe ranges.

## Temperature: a PI loop

```
error  = aim − measured                      (10 s average)
P      = Kp × error                           Kp = 20 % per °C
I      = I + (Kp / Ti) × error × 10 s         Ti = 15 min
heater = clamp(P + I, 0, ceiling)
```

- **Lambda tuning from the box's own physics:**
  - 60 W lifts the tub about 4.5 °C, so the gain is about 0.045 °C per %, and Kp ≈ 1 / gain.
  - The tub's time constant is about 15 min, which sets Ti.
  - The tune test measures both, and `tools/analyse_test.py` recommends new gains.
- **Anti-windup:** the integral doesn't grow further into the limit, and on its own it never exceeds the limit.
  - The **ceiling moves** with the heater's time limits (100 → 80 → 60 %), so the integral can't wind up against a limit it doesn't know about.
- **Bumpless control:**
  - In MANUAL the controller tracks your settings, so switching back to AUTO doesn't jump.
  - Changing Kp moves the integral by the same amount the P term changed, so the output stays where it was.
- **The heater is on/off**, so the percentage becomes on-time in a 2-second window. The pads and the air are far too slow to notice.

## Heater time limits

Two leaky buckets protect the pads' contact points and the plastic tub.

| Bucket | Fills while | Limit | Then |
|---|---|---|---|
| top | heat is above 80 % | 10 min | held at 80 % until empty |
| high | heat is above 60 % | 30 min | held at 60 % until empty |

- **A bucket drains at half speed** while the heat is at or below its line.
- **Why a bucket and not a timer:** a timer resets whenever the heat dips just below the line, so a PI loop wobbling between 79 and 81 % could beat it. A bucket can't be fooled that way.
- **Kept in RTC memory:** the buckets survive a reboot, so a crash loop can't reset them.

## Humidity: the adaptive fan controller (v1.1.0)

Every 2 minutes it decides, on the 2-minute average humidity **and its trend** (the change since the last decision).

| Humidity | Action |
|---|---|
| above the band | step up; if it's **still climbing** after a step up, the next step doubles (2 → 4 → 8 → 16 %) |
| inside the band | hold |
| below the band | step down (doubling while it keeps falling) and set a **dry cap**: no faster than this until the humidity is back over the middle of the band |

- **Temperature comes first:** the fan doesn't speed up while the heater is at its limit and the air is still 0.5 °C or more too cold.
- **Why a dry cap instead of a fixed fan ceiling:**
  - Case-hardening is caused by **dry air moving fast**: the surface seals before the middle can dry.
  - A fixed ceiling only stopped the box clearing damp air. In batch 1, phase 1 dripped a lot and the humidity stayed high.

## Out-of-reach warnings

**What they are:** each warning means a controller is at its limit and the reading still isn't where it should be. They're judged on the averages and raised with time hysteresis.

| Warning | Raised when |
|---|---|
| TEMP_LOW | the heater is at its ceiling and the air is still more than 1 °C below the aim |
| TEMP_HIGH | the heater is off and the air is still more than 1.5 °C above the aim |
| RH_HIGH | the fan is at 100 % and the humidity is still above the band |
| RH_LOW | the fan is at its minimum and the humidity is still below the band |
| MOULD_RISK | the humidity has been over 80 % for 2 hours |

**What happens:** they show on the dashboard, in the log and as phone messages. They never stop the batch; they explain why it's slower than planned.

## Weight and "done"

- **The two-press start:**
  1. An empty-rack zero, taken once the reading is still.
  2. A start weight, again only once it's still. "Still" means 3 × 20 s averages agreeing within 2 g.
- **During the batch:**
  - a median of each minute's 60 readings
  - jump detection: a step that holds is a strip falling, not drying
  - a drift clamp: meat loses at most about 2.5 % an hour
  - temperature compensation: −5.1 g/°C, measured on the box
- **Every reading gets an integrity grade (G / F / P).** On POOR, time-based rules take over until the weighing recovers.
- **At the end,** a zero check on the empty rack measures how far the scale drifted.
