"""Analyse a biltong tuning-test log (from fetch_log.py, or make_fake_test.py).

    python analyse_test.py test_0003.csv            any test (it reads which from the file)
    python analyse_test.py test_0003.csv --cap 100  tune for a different heater cap

HEAT test (heater 20 % up to the cap, 1 min a step):
  Did each step really run at its %, and how fast did the box warm at each one?
TUNE test:
  1. Room: the heater-off base and cool-down steps bracket it (straight line).
  2. Fit:  the two-part heat model (biltong_model.BoxModel) to every 10-s row.
  3. Tune: simulate the firmware's own PI loop on the fitted model for many
           Kp/Ti pairs; keep the fastest with little overshoot, then prefer the
           gentlest of the near-best (real boxes differ from models).
  4. Print the lines to paste into config.h; save plots and a summary next to the CSV.
CHECK test:
  Overshoot, settling time and steady error of each closed-loop step, and a verdict.
QUICK test (30 min):
  Did it heat, did the PI move the heater, is the log complete - a "does it work" check.
"""

import argparse
import math
import os
import sys

import numpy as np
from scipy.optimize import least_squares

from biltong_model import (BoxModel, DT, ROBUST_CASES, check_scenario, closed_loop, sensitivity_peak,
                           step_metrics)

KP_GRID = [5, 7, 10, 14, 20, 28, 40, 56, 80]                # % heat per C
TI_GRID_MIN = [3, 5, 7.5, 10, 15, 20, 30, 45, 60, 90]       # minutes
MS_LIMIT = 1.6         # robustness: gain margin >= 2.7x, phase margin >= 36 deg, on EVERY case
MIN_RPM = 200          # below this the fan isn't really turning (e.g. on USB power)
SKIP_AFTER_RESUME_S = 600


# ---------- Reading the log ----------

def num(cell):
    try:
        return float(cell)
    except ValueError:
        return math.nan


def read_log(path):
    meta, header, rows = {}, None, []
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.strip()
            if not line:
                continue
            if line.startswith("#"):
                for part in line[1:].split(","):
                    if "=" in part:
                        k, v = part.split("=", 1)
                        meta[k.strip()] = v.strip()
            elif line.startswith("t_s"):
                header = line.split(",")
            elif header:
                cells = line.split(",")
                if len(cells) >= len(header):
                    rows.append(cells[:len(header) - 1] + [",".join(cells[len(header) - 1:])])
    if header is None or not rows:
        sys.exit(f"{path}: no test data found (is it a test log?)")

    d = {name: np.array([num(r[i]) for r in rows]) for i, name in enumerate(header[:-1])}
    d["note"] = [r[-1] for r in rows]

    # Keep data rows only (the "end" / "stopped" rows have just a time and a note).
    keep = ~np.isnan(d["step"])
    for k in list(d):
        d[k] = d[k][keep] if k != "note" else [n for n, kp in zip(d["note"], keep) if kp]

    # Segments: a new one after every reboot ("resumed") - what happened while the
    # power was off isn't in the log, so the model restarts from the measurement.
    seg, s = [], 0
    for n in d["note"]:
        if "resumed" in n:
            s += 1
        seg.append(s)
    d["seg"] = np.array(seg)
    d["fan_eff"] = np.where(d["rpm"] >= MIN_RPM, d["fan_pct"], 0.0)   # no rpm = no air, whatever was asked
    d["valid"] = ~np.isnan(d["temp_c"]) & (d["rpm"] >= MIN_RPM) & ~np.isnan(d["heater_pct"])
    return meta, d


def step_rows(d, s):
    return np.where(d["step"] == s)[0]


def mean_last(d, s, seconds, mask=None):
    """Mean temperature over the last `seconds` of step s (and the time it's centred on)."""
    idx = step_rows(d, s)
    if len(idx) == 0:
        return math.nan, math.nan
    idx = idx[d["t_s"][idx] >= d["t_s"][idx[-1]] - seconds]
    if mask is not None:
        idx = idx[mask[idx]]
    if len(idx) == 0:
        return math.nan, math.nan
    return float(np.mean(d["temp_c"][idx])), float(np.mean(d["t_s"][idx]))


def step_names(d):
    """Each step's name, from the note on its first row ("start base" -> "base")."""
    return {s: d["note"][step_rows(d, s)[0]].replace("start ", "")
            for s in sorted(set(int(x) for x in d["step"]))}


def find_step(d, name, default=None):
    """The step number called `name` - so a shorter or reordered script still works."""
    return next((s for s, n in step_names(d).items() if n == name), default)


# ---------- The scale's temperature drift ----------

SCALE_LAGS_MIN = [0, 1, 2, 3, 5, 8, 12, 20]   # how late the load cell might warm, compared with the air


def smooth(t, x, tau_s):
    """x passed through a first-order lag of tau_s seconds; restarts after a gap in the log."""
    y = x.copy()
    for i in range(1, len(x)):
        dt = t[i] - t[i - 1]
        if tau_s > 0 and dt <= 60:
            y[i] = y[i - 1] + (x[i] - y[i - 1]) * (1.0 - math.exp(-dt / tau_s))
    return y


def fit_scale_temp(d):
    """How the EMPTY scale's reading moves with the box air: weight = a + k*T + creep*time.
    Tries a few lags (the cell may warm later than the air) and keeps the shortest one
    that fits about as well as any. Returns None if there's too little data, else
    (k in g per C, k's standard error, creep in g/h, lag in min, temperature swing in C)."""
    m = ~np.isnan(d["weight_g"]) & ~np.isnan(d["temp_c"])
    if m.sum() < 60:
        return None
    t, T, w = d["t_s"][m], d["temp_c"][m], d["weight_g"][m]
    best = None
    for lag in SCALE_LAGS_MIN:
        Tf = smooth(t, T, lag * 60.0)
        X = np.column_stack([np.ones(len(w)), Tf - Tf[0], t / 3600.0])
        coef, *_ = np.linalg.lstsq(X, w, rcond=None)
        r = w - X @ coef
        rms = float(np.sqrt(np.mean(r ** 2)))
        if best is None or rms < best[0] - 0.02:   # a longer lag has to fit clearly better
            cov = np.linalg.inv(X.T @ X) * float(np.sum(r ** 2)) / max(1, len(w) - 3)
            best = (rms, float(coef[1]), float(math.sqrt(cov[1, 1])), float(coef[2]), lag)
    _, k, se, creep, lag = best
    return k, se, creep, lag, float(np.max(T) - np.min(T))


def scale_temp_uncertainty(k, se):
    """The +- to put in config.h: never below 0.5 g/C or 10 % of k (the fit only
    sees one test), or 3 standard errors if the data was noisy."""
    return max(0.5, 0.1 * abs(k), 3.0 * se)


# ---------- TUNE test ----------

def fit_tune(d, room_a, t_a, room_b, t_b):
    """Fit the 6 box numbers (including the pads' warm-up lag) AND the room - a
    straight line, anchored by the base and cool-down steps, where the heater is
    off and the box shows the room. Tried from several starting guesses for the
    pad lag; the best fit wins (least-squares can settle in the wrong dip)."""
    t, temp, u, fan = d["t_s"], d["temp_c"], d["heater_pct"], d["fan_eff"]
    u = np.nan_to_num(u)
    valid = d["valid"].copy()
    # Ignore the first minutes after each reboot: the heavy parts' temperature is unknown then.
    for s in range(1, d["seg"].max() + 1):
        idx = np.where(d["seg"] == s)[0]
        valid[idx[t[idx] < t[idx[0]] + SKIP_AFTER_RESUME_S]] = False

    slope0 = (room_b - room_a) / ((t_b - t_a) / 3600.0) if t_b > t_a else 0.0

    def model_of(p):
        return BoxModel(*p[:6])

    hours = (t - t_a) / 3600.0

    def room_of(p):
        return p[6] + p[7] * hours

    def simulate(p):
        m, room = model_of(p), room_of(p)
        out = np.full(len(t), np.nan)
        for s in range(d["seg"].max() + 1):
            idx = np.where(d["seg"] == s)[0]
            first = idx[~np.isnan(temp[idx])]
            if len(first) == 0:
                continue
            out[idx] = m.simulate(u[idx], fan[idx], room[idx], ta0=temp[first[0]])
        return out

    def residuals(p):
        r = simulate(p) - temp
        r[~valid] = 0.0
        return np.nan_to_num(r)

    # Starting guess: the end of the full-heat step gives the lift per %.
    heat_end, _ = mean_last(d, find_step(d, "heat", 2), 600, d["valid"])
    cap_used = np.nanmax(u) if np.nanmax(u) > 0 else 100.0
    k20 = max((heat_end - room_a) / cap_used, 1e-3) if not math.isnan(heat_end) else 0.045
    g20 = 0.025
    #        b          g0         gf              h      c     pad lag  room    room drift
    lo = [1e-6,      1e-5,      0.0,            1e-4,  1e-6,  5.0,     room_a - 3, -3.0]
    hi = [1e-1,      1.0,       1e-2,           1.0,   1e-1,  1800.0,  room_a + 3,  3.0]
    best = None
    for pad_guess in (30.0, 120.0, 400.0):
        p0 = [k20 * g20, 0.7 * g20, 0.3 * g20 / 20, 0.025, 1e-3, pad_guess, room_a, slope0]
        p0 = [min(max(v, l * 1.01 + 1e-12), h * 0.99) for v, l, h in zip(p0, lo, hi)]
        fit = least_squares(residuals, p0, bounds=(lo, hi), x_scale="jac")
        if best is None or fit.cost < best.cost:
            best = fit
    p = best.x
    return model_of(p), room_of(p), simulate(p), valid, p


def fopdt(model, cap, fan=20.0):
    """First-order-plus-dead-time summary of the model's response to a full-heat step."""
    n = int(10 * 3600 / DT)
    y = model.simulate(np.full(n, cap), np.full(n, fan), np.zeros(n), 0.0)
    final = model.lift(cap, fan)
    tt = np.arange(n) * DT
    t28 = np.interp(0.283 * final, y, tt)
    t63 = np.interp(0.632 * final, y, tt)
    tau = 1.5 * (t63 - t28)
    theta = max(t63 - tau, 0.0)
    return final / cap, tau, theta


def robust_cases(model):
    """The fixed pessimistic boxes, plus one built from THIS box: pads twice as
    slow as the fit says, and the sensor 30 s late."""
    return ROBUST_CASES + [dict(gain=1.0, heater_lag_s=max(120.0, model.tau_p), delay_steps=3)]


def tune(model, cap, base_c):
    """Try every Kp/Ti pair on the grid. A pair only counts as SAFE if:
      - its sensitivity peak Ms <= MS_LIMIT on the fitted model AND on every
        pessimistic box in robust_cases() (a model always says "more gain is
        better"; the real box has delays the model can't see), and
      - the simulated check test on the fitted model has little overshoot and settles.
    Of the safe pairs: the smallest error area wins, then the gentlest of
    those within 10 % of it."""
    reach = model.lift(cap, 20)
    aim, fan, marks = check_scenario(base_c, reach)
    troom = np.full(len(aim), base_c)
    step = 0.6 * reach
    band = max(0.1, 0.1 * step)

    def run(kp, ti_min, case):
        ta, heat = closed_loop(model, kp, ti_min * 60, cap, aim, fan, troom, base_c, **case)
        up = step_metrics(ta, aim, marks[0], marks[1], band)
        down = step_metrics(ta, aim, marks[2], len(aim), band)
        fan_dev = float(np.max(np.abs(ta[marks[1]:marks[2]] - aim[marks[1]:marks[2]])))
        iae = float(np.sum(np.abs(ta - aim)) * DT / 3600.0)
        ok = up["overshoot"] <= band and down["overshoot"] <= band and up["settle_min"] is not None
        return dict(kp=kp, ti_min=ti_min, iae=iae, up=up, down=down, fan_dev=fan_dev, ok=ok, ta=ta, heat=heat)

    results = []
    cases = robust_cases(model)
    for kp in KP_GRID:
        for ti in TI_GRID_MIN:
            ms = max(sensitivity_peak(model, kp, ti * 60, **c) for c in cases)
            r = run(kp, ti, ROBUST_CASES[0])          # the fitted model, with the heater limits
            r["ms"] = ms
            r["safe"] = r["ok"] and ms <= MS_LIMIT
            results.append(r)
    good = [r for r in results if r["safe"]]
    if not good:
        return None, results, (aim, fan, marks, band)
    best = min(r["iae"] for r in good)
    near = [r for r in good if r["iae"] <= 1.10 * best]
    pick = sorted(near, key=lambda r: (r["kp"], -r["ti_min"]))[0]
    return pick, results, (aim, fan, marks, band)


def analyse_tune(meta, d, args, out_base):
    cap_file = int(float(meta.get("heater_cap", 100)))
    cap = args.cap or cap_file
    kp_now, ti_now = float(meta.get("kp", 20)), float(meta.get("ti_s", 900))
    lines = []
    say = lambda s="": (print(s), lines.append(s))

    room_a, t_a = mean_last(d, 1, 600, d["valid"])
    last = int(np.nanmax(d["step"]))
    room_b, t_b = (mean_last(d, last, 600, d["valid"]) if step_names(d)[last] == "cool" else (math.nan, math.nan))
    if math.isnan(room_a):
        sys.exit("No good temperatures in the base step - can't analyse.")
    if math.isnan(room_b):
        room_b, t_b = room_a, t_a + 1
        say("NOTE: the test didn't finish its cool-down: room assumed constant.")

    say(f"TUNE test, heater cap {cap_file} % in the test. Rows: {len(d['t_s'])}, "
        f"reboots: {d['seg'].max()}, rows without a turning fan: {int(np.sum(d['rpm'] < MIN_RPM))}")
    if cap_file < 100:
        lift_cfg = float(meta.get("lift_at_100", 4.5))
        say(f"NOTE: the heater was capped at {cap_file} %, so it only lifted the box about "
            f"{cap_file / 100 * lift_cfg:.1f} C - small next to how much a room wobbles. Trust the time "
            f"constants less; re-run at 100 % (LATER #7) for the real numbers.")
    say(f"Room (heater off): {room_a:.2f} C at the start, {room_b:.2f} C at the end")

    m, room, sim, valid, p = fit_tune(d, room_a, t_a, room_b, t_b)
    res = (sim - d["temp_c"])[valid]
    rms = float(np.sqrt(np.mean(res ** 2)))
    say(f"Model fit: RMS error {rms:.3f} C over {int(valid.sum())} rows "
        f"({'good' if rms < 0.1 else 'OK' if rms < 0.2 else 'POOR - look at the plot'})")
    say(f"Room drift found by the fit: {p[7]:+.2f} C per hour")

    lift20, lift50 = m.lift(100, 20), m.lift(100, 50)
    fast, slow = m.time_constants(20)
    k, tau, theta = fopdt(m, cap)
    say()
    say("THE BOX:")
    say(f"  Lift at 100 % heat: {lift20:.2f} C with the fan at 20 %, {lift50:.2f} C at 50 %"
        f"  (more air costs {lift20 - lift50:.2f} C)")
    say(f"  At this test's cap ({cap_file} %): {m.lift(cap_file, 20):.2f} C")
    say(f"  Pads' warm-up lag: {m.tau_p:.0f} s. Time constants at fan 20 %: {fast:.0f} s (air) and "
        f"{slow / 60:.1f} min (heavy parts)")
    say(f"  As one simple lag: gain {k:.4f} C per %, time constant {tau / 60:.1f} min, dead time {theta:.0f} s")

    # Is the box linear? Compare the model on the half-heat step.
    half = step_rows(d, find_step(d, "half", -1))
    half = half[valid[half]]
    if len(half) > 30:
        bias = float(np.mean((sim - d["temp_c"])[half[-30:]]))
        say(f"  Linearity: at half heat the model is {bias:+.2f} C off "
            f"({'linear enough' if abs(bias) < 0.15 else 'NOT linear - gains may need to differ by phase'})")

    # Load-cell drift with temperature (the rack is empty during the test).
    scale_lines = []
    fit = fit_scale_temp(d)
    if fit is None:
        say("  Load cell: no weights in the log - the scale's temperature drift wasn't measured")
    else:
        k_g, se, creep, lag, swing = fit
        say(f"  Load cell: {k_g:+.1f} g per C of box air (+-{se:.2f}), creep {creep:+.2f} g/h, "
            f"over a {swing:.1f} C swing ({k_g * 10 / 2500 * 100:+.2f} % of a 2.5 kg batch per 10 C)")
        if lag >= 2:
            say(f"  NOTE: the scale follows the air about {lag} min late. The firmware assumes no lag "
                f"(the quick test showed none): tell Claude.")
        if swing >= 2.0:
            scale_lines = [f"  constexpr float    SCALE_TEMP_G_PER_C        = {k_g:.1f}f;",
                           f"  constexpr float    SCALE_TEMP_UNCERT_G_PER_C = {scale_temp_uncertainty(k_g, se):.1f}f;"]
        else:
            say("  (the temperature only moved a little: too small to measure it well - keep the current value)")

    say()
    say(f"TUNING (simulated check test at a {cap} % cap):")
    pick, results, (aim, fan, marks, band) = tune(m, cap, room_a)
    now = next((r for r in results if abs(r["kp"] - kp_now) < 1e-6 and abs(r["ti_min"] * 60 - ti_now) < 1), None)
    if now is None:   # current gains aren't on the grid: simulate them too
        ta, heat = closed_loop(m, kp_now, ti_now, cap, aim, fan, np.full(len(aim), room_a), room_a)
        now = dict(kp=kp_now, ti_min=ti_now / 60, ta=ta, heat=heat,
                   ms=max(sensitivity_peak(m, kp_now, ti_now, **c) for c in robust_cases(m)),
                   up=step_metrics(ta, aim, marks[0], marks[1], band),
                   down=step_metrics(ta, aim, marks[2], len(aim), band),
                   fan_dev=float(np.max(np.abs(ta[marks[1]:marks[2]] - aim[marks[1]:marks[2]]))),
                   iae=float(np.sum(np.abs(ta - aim)) * DT / 3600.0))

    def describe(tag, r):
        st = r["up"]["settle_min"]
        settled = "never" if st is None else f"{st:.0f} min"
        say(f"  {tag}: Kp {r['kp']:g} %/C, Ti {r['ti_min']:g} min -> overshoot {r['up']['overshoot']:.2f} C, "
            f"settles (+-{band:.2f} C) in {settled}, "
            f"fan-step dip {r['fan_dev']:.2f} C, error area {r['iae']:.2f} C.h, "
            f"worst-case Ms {r['ms']:.2f} ({'safe' if r['ms'] <= MS_LIMIT else 'TOO TWITCHY'})")

    describe("Now        ", now)
    paste = []
    if pick is None:
        say("  No pair on the grid met the overshoot limit - check the plot; keep the current gains.")
    else:
        describe("Recommended", pick)
        paste += [f"  constexpr float    HEATER_KP          = {pick['kp']:.1f}f;",
                  f"  constexpr float    HEATER_TI_S        = {pick['ti_min']:g}f * 60.0f;",
                  f"  constexpr float    BOX_LIFT_AT_100PCT_C = {lift20:.2f}f;"]
    paste += scale_lines
    if paste:
        say()
        say("PASTE INTO include/config.h (replace the lines with the same names):")
        for line in paste:
            say(line)
    if pick is not None:
        say("Then run the CHECK test to confirm the gains on the real box.")

    if not args.no_plots:
        plot_heat(d, room, sim, valid, now, pick, aim, out_base)
    with open(out_base + "_summary.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"\nSaved {out_base}_summary.txt" + ("" if args.no_plots else f", {out_base}_fit.png, {out_base}_tuning.png"))


def plot_heat(d, room, sim, valid, now, pick, aim, out_base):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt

    h = d["t_s"] / 3600.0
    fig, ax = plt.subplots(3, 1, figsize=(11, 8), sharex=True, gridspec_kw=dict(height_ratios=[3, 1.3, 1.3]))
    meas = np.where(valid, d["temp_c"], np.nan)
    ax[0].plot(h, meas, ".", ms=2, color="#2a78d6", label="measured")
    ax[0].plot(h, sim, "-", lw=1.5, color="#eb6834", label="model")
    ax[0].plot(h, room, "--", lw=1, color="#888780", label="room (fitted)")
    ax[0].set_ylabel("air C")
    ax[0].legend(loc="upper right")
    ax[1].step(h, d["heater_pct"], where="post", color="#d85a30", label="heater %")
    ax[1].step(h, d["fan_eff"], where="post", color="#1d9e75", label="fan % (turning)")
    ax[1].set_ylabel("%")
    ax[1].legend(loc="upper right")
    ax[2].plot(h, np.where(valid, sim - d["temp_c"], np.nan), lw=0.8, color="#534ab7")
    ax[2].axhline(0, color="#888780", lw=0.5)
    ax[2].set_ylabel("model - measured C")
    ax[2].set_xlabel("hours")
    fig.suptitle("Tune test: measured vs fitted model")
    fig.tight_layout()
    fig.savefig(out_base + "_fit.png", dpi=110)
    plt.close(fig)

    hh = np.arange(len(aim)) * DT / 3600.0
    fig, ax = plt.subplots(2, 1, figsize=(11, 6), sharex=True)
    ax[0].plot(hh, aim, "--", color="#888780", label="aim")
    ax[0].plot(hh, now["ta"], color="#eb6834", label=f"now: Kp {now['kp']:g}, Ti {now['ti_min']:g} min")
    if pick:
        ax[0].plot(hh, pick["ta"], color="#2a78d6", label=f"recommended: Kp {pick['kp']:g}, Ti {pick['ti_min']:g} min")
    ax[0].set_ylabel("air C")
    ax[0].legend(loc="lower right")
    ax[1].step(hh, now["heat"], where="post", color="#eb6834")
    if pick:
        ax[1].step(hh, pick["heat"], where="post", color="#2a78d6")
    ax[1].set_ylabel("heater %")
    ax[1].set_xlabel("hours (simulated check test; fan 45 % from 3 to 4.5 h)")
    fig.suptitle("Tuning: the firmware PI on the fitted model")
    fig.tight_layout()
    fig.savefig(out_base + "_tuning.png", dpi=110)
    plt.close(fig)


# ---------- CHECK test ----------

def analyse_check(meta, d, args, out_base):
    kp, ti = float(meta.get("kp", 0)), float(meta.get("ti_s", 0))
    cap = int(float(meta.get("heater_cap", 100)))
    lines = []
    say = lambda s="": (print(s), lines.append(s))
    base, _ = mean_last(d, 1, 600, d["valid"])
    say(f"CHECK test with Kp {kp:g} %/C, Ti {ti / 60:g} min, heater cap {cap} %. Base (heater off): {base:.2f} C")

    temp, aim, valid = d["temp_c"], d["aim_c"], d["valid"]
    s2 = step_rows(d, 2)
    if len(s2) == 0:
        sys.exit("The check test didn't reach its first closed-loop step.")
    step_size = float(np.nanmean(aim[s2])) - base
    band = max(0.1, 0.1 * abs(step_size))
    say(f"Aim step: +{step_size:.2f} C. 'Settled' = within +-{band:.2f} C of the aim.")

    too_twitchy = too_slow = False
    names = {2: "aim step up", 3: "fan disturbance", 4: "aim step down"}
    for s in (2, 3, 4):
        idx = step_rows(d, s)
        idx = idx[valid[idx]]
        if len(idx) < 30:
            say(f"  Step {s} ({names[s]}): not enough data")
            continue
        m = step_metrics(temp[idx], aim[idx], 0, len(idx), band)
        at_limit = float(np.mean(d["heater_cmd"][idx] >= cap)) * 100
        st = m["settle_min"]
        settled = "never" if st is None else f"{st:.0f} min"
        if s == 3:
            dev = float(np.max(np.abs(temp[idx] - aim[idx])))
            say(f"  Step 3 (fan disturbance): biggest dip {dev:.2f} C, back within the band after {settled}, "
                f"heater at its limit {at_limit:.0f} % of the time")
        else:
            say(f"  Step {s} ({names[s]}): overshoot {m['overshoot']:.2f} C, settled after {settled}, "
                f"steady error {m['ss_error']:+.2f} C, heater at its limit {at_limit:.0f} % of the time")
            if m["overshoot"] > band:
                too_twitchy = True
            if st is None or st > 45 or abs(m["ss_error"]) > 0.1:
                too_slow = True
    say()
    if too_twitchy:
        say("VERDICT: TOO TWITCHY - it overshoots. Try gentler gains: lower Kp and/or longer Ti.")
    elif too_slow:
        say("VERDICT: TOO SLOW - it takes too long to reach the aim. Use the tune test's recommended "
            "gains (faster), or shorten Ti a step.")
    else:
        say("VERDICT: GOOD - keep these gains.")

    if not args.no_plots:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        h = d["t_s"] / 3600.0
        fig, ax = plt.subplots(2, 1, figsize=(11, 6), sharex=True)
        ax[0].plot(h, np.where(valid, temp, np.nan), ".", ms=2, color="#2a78d6", label="measured")
        ax[0].plot(h, aim, "--", color="#888780", label="aim")
        ax[0].set_ylabel("air C")
        ax[0].legend(loc="lower right")
        ax[1].step(h, d["heater_pct"], where="post", color="#d85a30", label="heater %")
        ax[1].step(h, d["fan_eff"], where="post", color="#1d9e75", label="fan %")
        ax[1].set_ylabel("%")
        ax[1].set_xlabel("hours")
        ax[1].legend(loc="upper right")
        fig.suptitle(f"Check test: Kp {kp:g}, Ti {ti / 60:g} min")
        fig.tight_layout()
        fig.savefig(out_base + "_check.png", dpi=110)
        plt.close(fig)
    with open(out_base + "_summary.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"\nSaved {out_base}_summary.txt" + ("" if args.no_plots else f", {out_base}_check.png"))


# ---------- HEAT test (step-up) ----------

def analyse_ramp(meta, d, args, out_base):
    """Heater off, then 20 %, 30 % ... up to the cap, 1 min each, then off.
    For each step: did the heater really run at that %, and did the air warm?
    (Every heated step should warm. The first warms fastest - it jumps 0 -> 20 %,
    twice the later +10 % steps - so faster-every-step isn't expected.)"""
    cap = int(float(meta.get("heater_cap", 100)))
    lines = []
    say = lambda s="": (print(s), lines.append(s))
    t, temp, valid = d["t_s"], d["temp_c"], d["valid"]
    steps = sorted(set(int(s) for s in d["step"]))

    say(f"HEAT test, heater cap {cap} %. {len(t)} rows over {t[-1] / 60:.0f} min; "
        f"reboots {d['seg'].max()}; rows without a turning fan {int(np.sum(d['rpm'] < MIN_RPM))}")
    base, _ = mean_last(d, 1, 60, valid)
    say(f"Start (heater off): {base:.2f} C")
    say()
    say("  step     asked  really ran   air at the end   warming rate")

    ok = True
    rates = []
    for s in steps[1:]:
        idx = step_rows(d, s)
        idx = idx[valid[idx]]
        if len(idx) < 3:
            continue
        name = d["note"][step_rows(d, s)[0]] or f"step {s}"
        asked = float(np.median(d["heater_cmd"][idx]))
        ran = float(np.mean(d["heater_pct"][idx]))
        end = float(np.mean(temp[idx[-2:]]))
        # Warming rate: the straight-line slope through the step's readings, in C per minute.
        rate = float(np.polyfit(t[idx] / 60.0, temp[idx], 1)[0])
        flag = ""
        if asked > 0 and ran < 0.9 * asked:
            ok = False
            flag = "   <- heater blocked part of the time (an interlock?)"
        say(f"  {name:<7} {asked:5.0f} %  {ran:7.0f} %     {end:7.2f} C      {rate:+.3f} C/min{flag}")
        if asked > 0:
            rates.append((asked, rate))

    say()
    if rates:
        say(f"Hottest point vs the start: +{float(np.nanmax(temp[valid])) - base:.2f} C")
        # Every heated step should warm (0.02 C/min is about the noise over one minute).
        cold = [a for a, r in rates if r < 0.02]
        if len(cold) == len(rates):
            ok = False
            say("  -> it didn't warm at any step: heater wired? pads connected? (pad test: about 2.4 ohm)")
        elif cold:
            ok = False
            say(f"  -> no warming at {', '.join(f'{a:.0f} %' for a in cold)}: a loose connection, or an interlock?")
    say()
    say("VERDICT: " + ("WORKS - the heater ran at every step and the box warmed." if ok
                       else "SOMETHING'S OFF - see the notes above."))

    if not args.no_plots:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        mins = t / 60.0
        fig, ax = plt.subplots(2, 1, figsize=(10, 6), sharex=True)
        ax[0].plot(mins, np.where(valid, temp, np.nan), ".-", ms=3, lw=0.8, color="#2a78d6")
        ax[0].axhline(base, color="#888780", lw=0.5)
        ax[0].set_ylabel("air C")
        ax[1].step(mins, d["heater_cmd"], where="post", color="#888780", lw=1, label="asked")
        ax[1].step(mins, d["heater_pct"], where="post", color="#d85a30", label="really ran")
        ax[1].set_ylabel("heater %")
        ax[1].set_xlabel("minutes")
        ax[1].legend(loc="upper left")
        fig.suptitle("Heat test: heater stepped up")
        fig.tight_layout()
        fig.savefig(out_base + "_heat.png", dpi=110)
        plt.close(fig)
    with open(out_base + "_summary.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"\nSaved {out_base}_summary.txt" + ("" if args.no_plots else f", {out_base}_heat.png"))


# ---------- QUICK test ----------

def analyse_quick(meta, d, args, out_base):
    """A 30-minute check that everything WORKS - not a tuning. Did it heat?
    Did the PI move the heater? Is the log complete?"""
    cap = int(float(meta.get("heater_cap", 100)))
    lift_cfg = float(meta.get("lift_at_100", 4.5))
    lines = []
    say = lambda s="": (print(s), lines.append(s))
    t, temp, valid = d["t_s"], d["temp_c"], d["valid"]

    gaps = np.diff(t)
    say(f"QUICK test, heater cap {cap} %. {len(t)} rows over {t[-1] / 60:.0f} min; "
        f"row spacing {np.median(gaps):.0f} s (longest gap {gaps.max():.0f} s); "
        f"reboots {d['seg'].max()}; rows without a turning fan {int(np.sum(d['rpm'] < MIN_RPM))}")
    rpm_on = d["rpm"][d["rpm"] >= MIN_RPM]
    if len(rpm_on):
        say(f"Fan: {np.median(rpm_on):.0f} rpm typical at {np.median(d['fan_pct']):.0f} %")

    base_rows = step_rows(d, 1)
    base_len = (t[base_rows[-1]] - t[base_rows[0]]) if len(base_rows) > 1 else 0
    base, _ = mean_last(d, 1, max(60.0, base_len / 2), valid)
    say(f"Base (heater off): {base:.2f} C")

    ok = True
    heat = step_rows(d, 2)
    heat = heat[valid[heat]]
    if len(heat) > 6:
        rise = float(np.mean(temp[heat[-6:]]) - base)
        rate = float(np.polyfit(t[heat[-12:]] / 60.0, temp[heat[-12:]], 1)[0]) if len(heat) >= 12 else math.nan
        expect = lift_cfg * cap / 100.0
        say(f"Heat step: +{rise:.2f} C in {(t[heat[-1]] - t[heat[0]]) / 60:.0f} min, still rising "
            f"{rate:+.3f} C/min at the end (the box would level off around +{expect:.1f} C)")
        if rise < 0.3:
            ok = False
            say("  -> it barely warmed. Heater wired? Interlock blocking (look for 'Heater: BLOCKED')?")
        if float(np.mean(d["heater_pct"][heat])) < 0.9 * cap:
            ok = False
            say(f"  -> the heater really ran {np.mean(d['heater_pct'][heat]):.0f} % on average, not {cap} %: "
                f"an interlock was blocking it part of the time")

    aim_rows = step_rows(d, 3)
    aim_rows = aim_rows[valid[aim_rows]]
    if len(aim_rows) > 6:
        aim = d["aim_c"][aim_rows]
        a = float(np.nanmean(aim))
        band = max(0.1, 0.1 * abs(a - base))
        m = step_metrics(temp[aim_rows], aim, 0, len(aim_rows), band)
        h = d["heater_cmd"][aim_rows]
        say(f"PI step (aim {a:.2f} C): heater moved between {h.min():.0f} and {h.max():.0f} %, "
            f"last 2 min {np.mean(temp[aim_rows[-12:]]):.2f} C ({np.mean(temp[aim_rows[-12:]]) - a:+.2f} from the aim)")
        if h.max() == h.min():
            ok = False
            say("  -> the PI never changed the heater: is the test really in a closed-loop step?")

    cool = step_rows(d, 4)
    cool = cool[valid[cool]]
    if len(cool) > 6:
        say(f"Cool step: {temp[cool[0]]:.2f} -> {temp[cool[-1]]:.2f} C in {(t[cool[-1]] - t[cool[0]]) / 60:.0f} min")

    w = d["weight_g"][valid & ~np.isnan(d["weight_g"])]
    if len(w) > 20:
        say(f"Scale: {np.mean(w):.1f} g average, noise +-{np.std(np.diff(w)) / math.sqrt(2):.1f} g between rows")
        fit = fit_scale_temp(d)
        if fit is not None:
            k_g, se, creep, lag, swing = fit
            say(f"Scale vs temperature: {k_g:+.1f} g per C (lag {lag} min) over a {swing:.1f} C swing - "
                f"rough; the tune test measures it properly")
    else:
        say("Scale: no weights in the log (not calibrated, or unplugged)")

    say()
    say("VERDICT: " + ("WORKS - the menu, heater, PI, log and fetch all did their job. Ready for the "
                       "3-hour tune test." if ok else "SOMETHING'S OFF - see the notes above."))

    if not args.no_plots:
        import matplotlib
        matplotlib.use("Agg")
        import matplotlib.pyplot as plt
        mins = t / 60.0
        fig, ax = plt.subplots(2, 1, figsize=(10, 6), sharex=True)
        ax[0].plot(mins, np.where(valid, temp, np.nan), ".-", ms=3, lw=0.8, color="#2a78d6", label="measured")
        ax[0].plot(mins, d["aim_c"], "--", color="#888780", label="aim (PI step)")
        ax[0].axhline(base, color="#888780", lw=0.5)
        ax[0].set_ylabel("air C")
        ax[0].legend(loc="upper left")
        ax[1].step(mins, d["heater_pct"], where="post", color="#d85a30", label="heater %")
        ax[1].step(mins, d["fan_eff"], where="post", color="#1d9e75", label="fan %")
        ax[1].set_ylabel("%")
        ax[1].set_xlabel("minutes")
        ax[1].legend(loc="upper right")
        fig.suptitle("Quick test")
        fig.tight_layout()
        fig.savefig(out_base + "_quick.png", dpi=110)
        plt.close(fig)
    with open(out_base + "_summary.txt", "w", encoding="utf-8") as f:
        f.write("\n".join(lines) + "\n")
    print(f"\nSaved {out_base}_summary.txt" + ("" if args.no_plots else f", {out_base}_quick.png"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv", help="a test log: test_NNNN.csv")
    ap.add_argument("--cap", type=int, default=None,
                    help="heater cap %% to tune for (default: the cap the test ran with)")
    ap.add_argument("--no-plots", action="store_true", help="skip the PNG plots")
    args = ap.parse_args()

    meta, d = read_log(args.csv)
    out_base = os.path.splitext(args.csv)[0]
    program = meta.get("program", "tune")
    if program == "tune":
        analyse_tune(meta, d, args, out_base)
    elif program == "heat":
        analyse_ramp(meta, d, args, out_base)
    elif program == "quick":
        analyse_quick(meta, d, args, out_base)
    else:
        analyse_check(meta, d, args, out_base)


if __name__ == "__main__":
    main()
