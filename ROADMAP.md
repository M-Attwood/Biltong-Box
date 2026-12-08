# Roadmap

Versions are `BOX.SOFTWARE.FIX` (see [CHANGELOG.md](CHANGELOG.md)). What's next, roughly in order.

## Now: box 1, version 1.2
- **Run 1.2.0 on the box** ([LATER.md](LATER.md) #35, #36): a 1 h full-heat check of the pads and the tub wall first, then batch 2. Watch the coupled heat-and-air controller, the meat-taken-off handling and the drying-curve forecast live.
- **The Under the hood page on the box** (#33).
- **Phone alerts on the box** (#29).
- **Drain hole and drip container** under the tub (#34). The phase 1 drips leave the box instead of evaporating inside it.
- **The remaining safety tests:** the fan stall, the over-temperature trip, the door interlock once the reed switch is in the tub.
- **The 3 h tune test and the check test,** then paste the recommended PI gains, or set them on the Under the hood page.

## Next: software (1.x)
| Idea | Why |
|---|---|
| Start, stop, profile and tare from the dashboard | Run a batch without touching the box. Needs the same two-step start as the button: a still zero, then a still start weight |
| Batch history overlay | Compare past batches' curves on one chart, to tune towards "the same every time" |
| Batch summary message | "Done: 4.1 days, 52 % lost, average 27.6 °C, 7.2 kWh". Energy from how long the heater ran |
| Smarter "done" forecast | Fit the drying curve's real shape (it slows down), and learn from past batches |
| Learn from the batch logs | Every batch is logged a minute at a time. Use them to suggest phase lengths per profile, tighten the no-scale fallback hours, track the scale's drift, and report energy per batch |
| Case-hardening watch | If the weight loss stalls early, lower the fan and let the humidity rise |
| Over-the-air updates | Update the firmware over Wi-Fi without opening the electronics box |

## Later: box 2 (2.0)
Ideas for the next physical build, parked until box 1 has done a few batches.

### Lessons from box 1
| Improvement | Why: what box 1 showed |
|---|---|
| **Better drainage.** A sloped floor or drip funnel into a drain fitting with a water trap, and a catch bottle outside | Batch 1: phase 1 drips a lot. The puddle keeps the air damp, and it's a hygiene problem. The drilled hole on box 1 is a stopgap |
| **A sturdier scale mount.** A rigid metal bracket on a frame (not the tub wall), the right spacers for the cell, an overload stop, and the fan on rubber mounts | The batten-in-a-plastic-tub mount flexes and creeps. The firmware needs a drift clamp, jump detection and temperature correction (−5.1 g/°C) to compensate |
| **A hardware thermal cut-off** (40–45 °C, normally closed) on the heater | A fifth safety layer that needs no software. Required before insulating |
| **A soldered control board** in place of jumper wires | Box 1's missing shared ground and loose jumpers cost bench time |

---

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
