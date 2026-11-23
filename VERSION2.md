# Smart Biltong Box — Version 2 Ideas

Parked on purpose. None of this is part of the version 1 build in [PLAN.md](PLAN.md). Come back to it once version 1 has done a few real batches.

---

## Cooling / humidity
| Idea | Notes |
|---|---|
| **Peltier module** (thermoelectric) | Can cool *and* heat (reverse the power). Its cold side condenses water, so it also works as a **dehumidifier**, useful on a humid porch. Downsides: weak for a 215 L box, about 5–6 A at 12 V, and it needs a drain for the water. Only worth it if summer batches prove to be a real problem |
| Small compressor cooling (fridge-style) | Real cooling, but a big step up in cost and complexity |
| Free option first | Put the box somewhere shaded and cool in summer |

## Cheap physical additions
| Idea | Why | Approx. cost |
|---|---|---|
| Rubber mounts for the fan | Fan vibration makes the scale jitter | ~$2 |
| ~~Foam seal on the door~~ | Moved into version 1 (the front-door design has an EPDM seal) | — |
| Intake baffle | Spreads the incoming air so no strip sits in a draught | Offcut |
| Small internal **stir fan** (60–80 mm, ~1 W) | Circulation, not ventilation: evens out the temperature and speeds surface drying at no heat cost. Only if the step-11 test shows more than ~3 °C top-to-bottom spread (see design/DESIGN_CALCS.md §6.3) | ~$10 |
| Acrylic viewing window + 12 V LED strip | Check the meat without opening the lid (opening disturbs the climate and the weight) | ~$15 |
| Buzzer (from the kit) | Beep on done or on a fault | Free |
| Handles on the sides | A 30 kg box is awkward to move | ~$10 |
| Baking-paper tray liner | Cleaning in seconds | Cents |
| Evenly spaced rod notches | Consistent spacing gives consistent drying | Free |
| Foam insulation boards outside (porch/garage) | Less heater power on cold nights, steadier temperature | ~$20 |

## Software extras
| Idea | Why |
|---|---|
| Batch summary message | "Done: 4.1 days, 52 % lost, average 27.6 °C, 7.2 kWh ≈ $2.10". Energy estimated from how long the heater ran |
| Batch notes | Record the cut, marinade and thickness per batch, and compare what worked |
| Case-hardening watch | If weight loss stalls early, gently lower the fan and raise humidity |
| Smarter predicted finish | Learns from past batches to predict the finish time more accurately |
| Empty-box check | Compares against the remembered empty weight at start; catches a missing tray or a rod left out |
| Hold mode | After done, keeps air moving gently for X hours, then stops |
| Maintenance reminders | Clean the tray, check the fly screen, every few batches |
| Wireless (OTA) updates | Update the code over Wi-Fi without opening the electronics box |
| Test mode | Run a whole batch with fake sensors and sped-up time. Part of this may be needed in version 1 (build step 7) to test the logic safely |

## Considered and skipped
- **UV light for mould:** an eye and material hazard, and humidity control already covers mould.
- **Room sensor, meat probes, ROS2:** too complex for the goal.
