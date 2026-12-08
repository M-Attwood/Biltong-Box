# Testing

**The approach:** every feature is tested on the bench before it's trusted with meat, and [`LATER.md`](../LATER.md) is the running log. Each open test lists what's known, the exact steps, and what result to expect.

## Test programs on the box

Start one from the Serial console, or with 5 quick button presses in READY. Each logs to flash.

| Program | Length | What it shows |
|---|---|---|
| **heat** (`u`) | ~16 min | the heater steps 20 → 100 % in 1-minute steps: does every level heat? |
| **quick** (`q`) | 30 min | menu, heater, PI, logging and log fetch, end to end |
| **tune** (`i`) | 3 h | an empty-box step response, to fit the box's thermal model |
| **check** (`v`) | 2.75 h | closed-loop steps using the live PI gains, scored as good / too slow / too twitchy |

## PC tools (`firmware/tools/`)

| Tool | Does |
|---|---|
| `fetch_log.py` | pulls the newest test log off the box over USB |
| `analyse_test.py` | fits a first-order-plus-dead-time model, recommends PI gains (lambda tuning), scores check runs, plots |
| `make_fake_test.py` · `biltong_model.py` | fake boxes with known physics and an exact copy of the firmware's PI, to test the analysis itself |
| `dashboard_mock.py` | a pretend box serving both web pages, with working controls and settings |

## Results so far

**Quick test, 2026-11-20:** see the [log](../test_logs/quick_2026-11-20.csv) and the [summary](../test_logs/quick_2026-11-20_summary.txt).

<p align="center"><img src="../test_logs/quick_2026-11-20_quick.png" alt="Quick test plot" width="85%"></p>

- **Base:** the box sat at 25.8 °C with the heater off.
- **Heat step:** +0.6 °C in 10 min, still rising, heading for about +2.7 °C at the 60 % test cap.
- **PI hold:** the heater settled between 52 and 60 %, ending 0.18 °C from the aim.
- **Scale noise:** ±0.1 g between rows.
- **Verdict:** WORKS.

## Status

| Area | Done | Next |
|---|---|---|
| Fan | rpm against duty; the tach noise fix | the stall test |
| Heater | switching, the pull-down (unplugged = off), the fan-0 interlock | over-temperature trip, the door interlock in the tub |
| Scale | raw readings, calibration with 1.4 kg, noise | the stuck-DOUT check with R9 fitted, the water-bottle batch |
| Climate | the quick test; batch 1 (89 h, [findings](../test_logs/batch_0005_findings.md)); the box model checked against batch 1 | the tune and check tests; v1.2.0's 1 h full-heat check, then batch 2 |
| Connectivity | Wi-Fi, `biltong.local`, the dashboard | phone alerts once the app is installed; the Under the hood page on the box |
| Web UI | both pages against the mock: desktop, phone, dark mode, controls, range checks, reset | — |
