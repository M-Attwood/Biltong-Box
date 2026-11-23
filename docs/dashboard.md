# Dashboard

The box serves two pages on the home network at `http://biltong.local`, or at its IP address. Both use the Droog brand from the [product page](../marketing/droog.html).

## The dashboard (`/`)

<p align="center"><img src="images/dashboard-hero.png" width="100%"></p>

- **Hero:** the phase as a headline, a status line with "done around …", and the big numbers.
- **Front panel:** the box's six LEDs mirrored live (the same rules as `renderLeds()`), readouts, the progress bar, and the heater / fan / door / Wi-Fi line.
- **Graphs, drawn as SVG at the screen's real width and thinned to about one point per pixel:**
  - weight lost, with the target, the Drying 2 goal, the phase stripes and a forecast
  - temperature against each phase's aim
  - humidity inside each phase's band
  - heater and fan output
- **Recipe cards, events and log downloads.**

## Under the hood (`/hood`)

<p align="center"><img src="images/hood-controls.png" width="100%"></p>

- **Controls:** AUTO / MANUAL, heater and fan sliders, the door switch.
- **Live internals:** every subsystem's state, refreshed every 2 s.
- **Settings:** 24 numbers, each range-checked on the box and saved to flash, with "reset all to defaults".
- **Firmware (v1.2.0):** the newest GitHub release, and a button to install it (see [remote.md](remote.md)).
- **Access:** at home there's no PIN, by choice; anyone on the home Wi-Fi can use the page. Remotely it needs the PIN. The safety layers can't be changed from either.

## Endpoints

| Method | Path | What |
|---|---|---|
| GET | `/` · `/hood` · `/droog.css` | the pages and their shared stylesheet |
| GET | `/api/now` | live readings, plus the recipe (JSON) |
| GET | `/api/tech` | every technical detail (JSON) |
| GET | `/api/settings` | the editable settings, with their ranges and defaults |
| GET | `/api/files` · `/log?file=` | the CSV logs, streamed from flash. File names are checked, so nothing but a plain `.csv` can be read |
| POST | `/api/control` | `cmd` = auto · manual · heater · fan · door, plus `value` |
| POST | `/api/set` · `/api/settings/reset` | change one setting / reset them all |
| POST | `/api/ota` | `tag` = a GitHub release to install, e.g. `v1.2.1` |

The same pages work from anywhere through the cloud link: see [remote.md](remote.md).

## How it stays safe to run alongside the drying

- **The web server has its own FreeRTOS task on core 0.** Serving a 300 KB log never delays the heater window or the watchdog.
- **Reading:** once a second `loop()` publishes a snapshot under a **mutex**, and the web task answers from its own copy.
- **Changing:** the web task never changes anything itself. It puts a command on a **queue**, and `loop()` carries it out with the same functions as the keys and the button. So the interlocks, the time limits and the MANUAL time-out all still apply.
- **The browser does the work:** all drawing and maths (the drying-rate fit and the forecast) happen in the browser, with no chart library. The brand fonts load in the background, and the pages work on the home Wi-Fi alone.

## Working on the pages without the box

```bash
python firmware/tools/dashboard_mock.py      # then open http://localhost:8765
```

It serves both pages straight out of the firmware's headers, with a made-up 40-hour batch. The controls and settings work and are range-checked like the real ones.
