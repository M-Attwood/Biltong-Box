# PC tools: tuning the heater from real data

Run these from a terminal in the `firmware` folder (VS Code: Terminal → New Terminal).
They use two Pythons on your PC:

| Script | Runs with | Does |
|---|---|---|
| `fetch_log.py` | PlatformIO's Python (it has the serial library) | Gets the newest test log off the box over USB |
| `analyse_test.py` | your normal `python` (numpy, scipy, matplotlib) | Fits the model, recommends gains, or scores a check test |
| `make_fake_test.py` | your normal `python` | Makes fake test logs from a known box, to try or test the analysis |
| `biltong_model.py` | (shared code) | The heat model and an exact copy of the firmware PI |
| `analyse_batch.py` | your normal `python` | A finished batch's log: chart, per-phase numbers, the drying fit (where the weight is heading), weight steps, energy. `python tools/analyse_batch.py ../test_logs/batch_0005.csv --target 52` |
| `climate_sim.py` | your normal `python` | Whole batches on a model of the box (heat, water, meat; calibrated on batch 1) with each firmware version's climate controller, in 4 rooms x 2 fans. `--check ../test_logs/batch_0005.csv` tests the meat model; `--plot --only 0,2,9 --out ../docs/images/controller_sim.png` draws the comparison. Its `Brain12` is a line-for-line copy of `ClimateControl::decideFan()`: change one, change both |

## The full loop

1. **On the box:** 5 quick presses in READY, pick **tune**, long press. Leave it 3 h (tub empty, door shut, steady room).
2. When the screen says **TEST DONE**: unplug the XT30, plug in USB, close the Serial Monitor, then:
   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" tools\fetch_log.py
   ```
   The log is saved in `..\test_logs\` (next to `firmware\`).
3. Analyse it:
   ```powershell
   python tools\analyse_test.py ..\test_logs\test_0001.csv
   ```
   It prints what it found about the box and the lines to paste into `include/config.h`:
   three for the heater, and two for how much the scale drifts with temperature
   (`SCALE_TEMP_…`, measured on the empty rack, so run the tune test with nothing hanging).
   It also saves `_fit.png`, `_tuning.png` and `_summary.txt` next to the CSV.
4. Paste the lines, build, upload. Then run the **check** test the same way (about 2.75 h) and analyse it:
   it says GOOD, TOO SLOW or TOO TWITCHY.

## The heat test (about 12 minutes): is the heater working?

Menu → `heat`, or `u` in the Serial Monitor. Heater off 2 min, then 20 %, 30 %, 40 % … up to the
heater cap, 1 minute each, then off 5 min (the step sizes are in `config.h`, `HEAT_RAMP_…`).
The analysis lists each step: what was asked, what the heater **really** ran (it's less if an
interlock blocked it), and how fast the air warmed. Every heated step should warm.

## The 30-minute quick test

Same menu (5 quick presses → `quick`), or `q` in the Serial Monitor. The steps:
heater off 5 min, full heat (at the cap) 10 min, the PI holding the base + half the reach for 10 min, then off 5 min.
Fetch and analyse it the same way. It says **WORKS** or what's off.
It proves the chain works; it's too short to tune from.

## Try it now, with no board

```powershell
python tools\make_fake_test.py --out ..\test_logs\fake
python tools\analyse_test.py ..\test_logs\fake\fake_tune.csv
python tools\analyse_test.py ..\test_logs\fake\fake_heat.csv
python tools\analyse_test.py ..\test_logs\fake\fake_check.csv
```
The fake box's true numbers are printed by `make_fake_test.py`; the analysis should find them.
By default the fake box is shaped like **your** box (`--box real`, from the 2026-11-20 quick test);
`--box paper` is the original design estimate.

## The model

Three parts, one after another: **pads → air → heavy parts** (tub walls, hook board, later the meat).
- The **pads' warm-up lag** delays the heat. Your quick test showed it: the air waited about a minute to
  move, and kept warming after the heater went off.
- The **air** is small and fast (about 1 minute at fan 20 %; 30 s flush at fan 90 %).
- The **heavy parts** are slow (about 12 minutes on your box).

The fit finds all of these, plus the room's drift, from every 10-s row.

## How the tuning chooses

It simulates the firmware's own PI loop on the fitted model for 90 Kp/Ti pairs.
A pair is only **safe** if its sensitivity peak Ms ≤ 1.6 (at least 2.7× gain margin
and 36° phase margin). That has to hold on the fitted model **and** on pessimistic
versions of it: pads twice as slow as fitted, a late sensor, and ±50 % heater strength.
Of the safe pairs it takes the one with the least error, then the gentlest of
those within 10 % of it.

**Why 3 hours is enough** (was 12.5 h until 2026-11-21): on fake boxes shaped like
yours, the 3 h test's model was a bit less exact (lift ~10 % high, the slow time
constant 15–55 % off), but every pair of gains it recommended was still safe on the
true box (Ms ≤ 1.6) and settled as fast as the 12.5 h test's. The safety margins absorb
the extra model error.

**Limits:** with no room sensor, the room is assumed to drift in a straight line,
so run the test somewhere steady (an inside room). A test with the heater capped below
100 % still works, but its time constants are less trustworthy.
