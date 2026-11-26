# Batch 5 (batch 1 for real): findings

Box 1, firmware v1.0.0, MEDIUM (52 % to lose), 1545 g of meat. 89.3 h, a row a minute, no gaps.
Chart: [batch_0005_analysis.png](batch_0005_analysis.png). Numbers: [batch_0005_summary.txt](batch_0005_summary.txt).
Made with `python tools/analyse_batch.py ../test_logs/batch_0005.csv --target 52 --fan-caps 60,50,40` (from `firmware/`).

## What happened

| Phase | Hours | Air °C (aim) | RH % (band) | RH in band | Fan (ceiling) | Heater | Lost |
|---|---|---|---|---|---|---|---|
| Drying 1 | 12.0 | 24.5 (23.0) | 76 (50–60) | 0 % | 59 (60) | 0 % | 0 → 9.5 % |
| Drying 2 | 59.1 | 26.2 (27.5) | 61 (40–50) | 0 % | 50 (50) | 62 % | → 41.7 % |
| Finishing | 18.2 | 25.1 (25.0) | 61 (45–55) | 0 % | 40 (40) | 33 % | → 44.6 % |

## Findings

1. **The strip taken off ended the batch.**
   - At 88.7 h the weight fell 152 g in a minute. The box counted it as drying: "lost" jumped from 44.6 % to 54.2 %, past 52 %, and it said DONE 35 min later.
   - The meat still hanging was at about **45–46 %**, nearer WET than MEDIUM.
   - Drying never removes more than about 0.3 g a minute (20 g/h at its fastest), so a 152 g step can only be meat leaving.
2. **The air was too damp for the target, all batch.**
   - The humidity was never in its band, not for one minute, in any phase.
   - The fan sat on its ceiling 96–98 % of the time, so the humidity controller had nothing left.
   - The weight follows a curve that flattens out: **W = 783 g + A·e^(−t/35 h)**, fitting within ±3.3 g. Meat dries towards a balance with the air around it, and in this air that balance was **~49 % lost**.
   - The 52 % target sat below that floor, so it could never have been reached by drying.
3. **Where the damp came from.**
   - Early: the meat itself and the drip puddle. The box air held 17–18 g of water per m³.
   - Late: the room. By the end the meat gave off only 1–2 g/h, yet the box air still held 15–16 g/m³: that's the room air coming in, about 25 °C at 65 % RH.
   - In the last 8 h the humidity rose from 57 % to 67 % while the heater was off, so the room got warmer and wetter.
   - The box can only be as dry as the air it draws in, plus what heating does. Heating that air to 27.5 °C gives ~57 % RH; 45 % would need ~31 °C or drier air.
4. **The heater ran out of headroom in Drying 2.**
   - For 15 h the PI loop held **27.4 ± 0.2 °C**.
   - From ~28 h the air sagged to 25–26 °C (TEMP_LOW 37 % of the batch). Meanwhile the heater sat on its time limits: 60 %, with bursts to 80 % and 100 %.
   - About 36 W sustained can't hold +3–5 °C over the room with the fan at 50 %.
   - The effect on drying was modest: the slowdown from 13 to 5 g/h is the meat's middle, not the air. The vapour-pressure deficit at the surface was higher late (1.38 kPa) than early (1.25 kPa).
5. **Drying 1's aim (23 °C) was below the room.** The box sat at 24–26 °C with the heater off, raising TEMP_HIGH for 10 h. It can't cool.
6. **The fan ceilings were the limit.** v1.1.0 already removes them. The most to gain is early, when the box air holds far more water than the room's. Late, the room sets the floor, and more air also carries more heat out.
7. **The scale.**
   - Very clean: ±3.3 g around the curve.
   - The zero drifted **+13.7 g** over 89 h (0.9 points of loss): mount creep.
   - A +16 g step at 7.5 h (something touched or shifted) dropped the grade from GOOD to FAIR.
8. **Energy.** The heater used 2.6 kWh, about $0.80.
9. **What the log couldn't tell.** It has no clock time (day or night?), no room temperature or humidity, no profile or target, and no heater "asked vs allowed" or fan rpm.

## Corrections (2026-11-26, after a closer look)

- **How the batch ended.** The strip taken off made the weighing POOR (the 152 g step counted against integrity). After 30 min the timed rule took over, and Finishing's 18 h were already up, so the box said DONE. Same cause, a different path than "% lost passed 52 %".
- **"52 % was never reachable" was too strong.** Refitting the curve on sliding 24–36 h windows puts the floor anywhere from ~47.5 % to ~51 % as the room changed. The fair version: it was heading for roughly 48–51 %, so 52 % was at the edge, and days away. A one-curve fit before ~50 h says little (the first fits said 62–76 %).
- **The fan.** At 71 h the fan dropped from 50 % to 22 % and back to 40 %, and the water in the air stayed at 13.6 g/m³. The fan barely moved the humidity; the heat and the room air set it.

All of the firmware items below are in v1.2.0 (see [CHANGELOG](../CHANGELOG.md)).

**Replayed with v1.2.0** (batch 1's weather rebuilt from this log; [control system](../docs/control-system.md#batch-1-again-with-v12)):
- Drying 2 would have ended at ~60 h instead of 71 h.
- It would have been at ~46.6 % lost when the strip came off, instead of 44.6 %.
- It would have reached 45 % at ~75 h.
- 52 % is still out of reach in that weather.

## Where to improve

**Firmware**
1. **Meat taken off or added:** a step over ~30 g that stays scales the start weight by after/before, so "% lost" carries on for the meat still hanging. A step never ends a phase.
2. **Finish on the curve, not just the clock:**
   - fit the floor while drying, and warn early when the target is below it ("in this air it stops near 49 %");
   - offer to finish at the plateau, so SLOW_DRYING isn't left until 1.5× the timed hours;
   - make the dashboard's "done around" use the same fit.
3. **Warnings that mean something.**
   - Drying 1: no heat, aim at the room temperature.
   - Show one "the room air is too damp for this band" notice when the fan is maxed out, instead of RH_HIGH 96 % of the time.
4. **Log more:** the clock time, the profile and target at START, heater asked/allowed, fan rpm, and the room's air (once there's a sensor).

**Hardware**
1. **Drain hole and container** (LATER #34): the puddle's water stays out of the air.
2. **A room sensor:** a second SHT31 at I²C 0x45 (the driver exists) or the spare DHT11. Without it you can't tell whether the box or the room is the limit.
3. **Insulation:** the heater can then hold 27.5 °C with the fan up, which also lowers the humidity.
4. **Drier air in:** run it in the driest room (an air-conditioned one), or put a small dehumidifier near it in humid weather.
5. **Even, thinner strips:** the slow end is the middle of the thickest strips. Drying time grows with thickness squared.
