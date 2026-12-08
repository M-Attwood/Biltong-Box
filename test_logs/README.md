# Test logs

Real data from box 1, copied off the box's flash. Nothing here is simulated. The model runs live in [`firmware/tools/`](../firmware/tools/README.md).

| File | What it is |
|---|---|
| [batch_0005.csv](batch_0005.csv) | **Batch 1:** 89.3 h, a row every minute (5,361 rows), firmware v1.0.0, MEDIUM profile (52 % to lose), 1,545 g of meat |
| [batch_0005_analysis.png](batch_0005_analysis.png) | Its chart: weight with the drying fit and target, air temperature, heater, humidity, fan and drying rate |
| [batch_0005_summary.txt](batch_0005_summary.txt) | Its numbers: per phase, the drying fit, weight steps, the zero check and energy |
| [batch_0005_findings.md](batch_0005_findings.md) | What it showed, the corrections after a second look, and what changed in v1.2.0 |
| [quick_2026-11-20.csv](quick_2026-11-20.csv) | **The 30-minute quick test:** heater off, a heat step, a PI hold and a cool-down, a row every 10 s |
| [quick_2026-11-20_quick.png](quick_2026-11-20_quick.png) | Its chart |
| [quick_2026-11-20_summary.txt](quick_2026-11-20_summary.txt) | Its verdict: the menu, heater, PI loop, log and fetch all worked |

**Why "batch_0005" is batch 1:** the box numbers every batch it starts, and batch 5 was the first real one.

## Batch log columns (batch_0005.csv)

| Column | Unit | What |
|---|---|---|
| `batch_s` | s | Seconds since START |
| `phase` | | DRYING 1, DRYING 2, FINISHING, then DONE |
| `temp_c` | °C | Air temperature from the SHT41, near the fan |
| `rh_pct` | % RH | Air humidity from the SHT41 |
| `weight_g` | g | What hangs on the hook board, with the empty rack zeroed out |
| `fan_pct` | % | Fan PWM duty |
| `heater_pct` | % | Heater output, as a share of full power |
| `loss_pct` | % | Weight lost since START, the number "done" is judged on (empty until the start weight is taken) |
| `integrity_pt` | ± points | How far `loss_pct` can be trusted, from what the scale measured. It sets the G / F / P weighing grade |
| `note` | | The event (`start`, `change`, `warning`, `zero_check`) and any active warnings, such as `RH_HIGH`, `TEMP_LOW` or `WEIGHT_JUMP` |

Firmware v1.2.0 adds `clock`, `aim_c`, `fan_rpm` and `plateau_pct` (where the drying curve is heading), so read the columns by name, not by position. The full list is at the top of [`batch_log.h`](../firmware/include/batch_log.h).

## Re-running the analysis

From `firmware/`:

```bash
python tools/analyse_batch.py ../test_logs/batch_0005.csv --target 52 --fan-caps 60,50,40
python tools/climate_sim.py --check ../test_logs/batch_0005.csv
```

The first rebuilds the chart and the summary. The second checks the box model against batch 1's weight. More in the [tools README](../firmware/tools/README.md).
