"""analyse_batch.py - what a finished batch's log says, and where to improve.

Reads a batch log (batch_NNNN.csv from the box: a row a minute) and writes,
next to it:
  <name>_analysis.png   weight + fit, temperature, heater, humidity, fan, drying rate
  <name>_summary.txt    the numbers: each phase, the drying fit, weight steps, energy

    python tools/analyse_batch.py ../test_logs/batch_0005.csv
    python tools/analyse_batch.py ../test_logs/batch_0005.csv --target 52 --fan-caps 60,50,40

--target    the profile's % to lose: 45 WET, 52 MEDIUM, 62 DRY. v1.2.0 logs it in the start
            row ("start MEDIUM 52% 1545g"); older logs need it given (default 52)
--fan-caps  the fan ceilings the batch ran with, if any (v1.0.0 had 60,50,40)

The aims and humidity bands are read from include/recipe.h.
"""

import argparse
import re
from pathlib import Path

import matplotlib
matplotlib.use("Agg")
import matplotlib.pyplot as plt
import numpy as np
import pandas as pd
from scipy.optimize import curve_fit

HERE = Path(__file__).resolve().parent
PHASES = ["DRYING 1", "DRYING 2", "FINISHING"]
HEATER_W = 60.0          # 2 x 30 W pads
STEP_G = 30.0            # a change this big within a minute isn't drying: meat taken off or added

# Droog's colours (web_css.h), and a neutral for aims and bands
MEAT, HEAT, COOL, OK, INK, MUTED, LINE, SHADE = "#7A1F24", "#C27F1F", "#3A68A8", "#4C7A38", "#1E1A18", "#675E58", "#DCD5CC", "#EEE9E2"


def read_recipe():
    """{phase: (aim C, rh low, rh high)} from include/recipe.h."""
    text = (HERE.parent / "include" / "recipe.h").read_text(encoding="utf-8")
    out = {}
    for key, name in (("DRYING1", "DRYING 1"), ("DRYING2", "DRYING 2"), ("FINISHING", "FINISHING")):
        m = re.search(r"RECIPE_%s\s*\{\s*([\d.]+)f?,\s*([\d.]+)f?,\s*([\d.]+)f?" % key, text)
        out[name] = tuple(float(x) for x in m.groups())
    return out


def sat_vp_kpa(t):
    """Saturation vapour pressure of water, kPa (Tetens)."""
    return 0.6108 * np.exp(17.27 * t / (t + 237.3))


def find_steps(df):
    """Weight steps that aren't drying: > STEP_G within a minute, and still there 5 min later."""
    steps = []
    w = df.weight_g.to_numpy()
    for i in np.where(np.abs(np.diff(w)) > STEP_G)[0]:
        before = np.median(w[max(0, i - 5):i + 1])
        after = np.median(w[i + 1:i + 6])
        if len(w[i + 1:i + 6]) >= 3 and abs(after - before) > STEP_G and df.phase.iloc[i + 1] != "DONE":
            steps.append((df.h.iloc[i + 1], before, after))
    return steps


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("csv")
    ap.add_argument("--target", type=float, default=None, help="%% to lose (default: from the log, else 52)")
    ap.add_argument("--fan-caps", default="", help="fan ceilings per phase, e.g. 60,50,40")
    args = ap.parse_args()

    path = Path(args.csv)
    df = pd.read_csv(path)
    if args.target is None:   # v1.2.0's start row says it: "start MEDIUM 52% 1545g"
        m = re.search(r"start \w+ (\d+)%", " ".join(df.note.fillna("")))
        args.target = float(m.group(1)) if m else 52.0
    df["h"] = df.batch_s / 3600
    recipe = read_recipe()
    caps = dict(zip(PHASES, (float(c) for c in args.fan_caps.split(",")))) if args.fan_caps else {}
    run = df[df.phase != "DONE"]
    lines = []
    say = lines.append

    # ---- start weight, steps, the end ----
    # The start weight the box is using: weight / (1 - loss), over the 10 h before
    # the end or the first weight step. (Not the first rows: the box's temperature
    # correction shifts its grams against the raw column by a few g per degree.)
    steps = find_steps(run)
    end_h = steps[0][0] - 0.05 if steps else run.h.max()
    k = df.loss_pct.notna() & (df.h > end_h - 10) & (df.h < end_h)
    start_g = float(np.median(df.weight_g[k] / (1 - df.loss_pct[k] / 100)))
    target_g = start_g * (1 - args.target / 100)
    zero = re.search(r"zero_check ([+-][\d.]+)g", " ".join(df.note.fillna("")))
    zero_g = float(zero.group(1)) if zero else 0.0
    say(f"{path.name}: {run.h.max():.1f} h, {len(df)} rows. Start weight {start_g:.0f} g; "
        f"target {args.target:.0f} % = {target_g:.0f} g.")
    end_phase = df.phase.iloc[-1]
    say(f"Ended {end_phase} at {df.loss_pct.dropna().iloc[-1]:.1f} % lost (as the box counted it).")
    if zero:
        say(f"End-of-batch zero check: the empty rack read {zero_g:+.1f} g, so the scale had drifted that much.")

    # Weight that was taken off (or added): the meat still hanging is scaled by after/before.
    scale = 1.0
    for h, before, after in steps:
        kind = "taken off" if after < before else "added"
        rest_loss = (1 - before / (start_g * scale)) * 100
        say(f"Weight step at {h:.2f} h: {before:.0f} -> {after:.0f} g ({after - before:+.0f} g, meat {kind}?). "
            f"The meat on the rack had lost {rest_loss:.1f} % just before.")
        scale *= after / before
    honest_end = df.weight_g[run.index[-1]]
    true_loss = (1 - (honest_end - zero_g) / (start_g * scale)) * 100
    if steps or zero:
        say(f"Loss of the meat still on the rack, counting steps as removals and the zero drift: {true_loss:.1f} %.")

    # ---- each phase ----
    df["vpd"] = sat_vp_kpa(df.temp_c) * (1 - df.rh_pct / 100)
    say("\nPhase        hours  air C (aim)   in +-0.5  RH % (band)    in band  fan %    heater %  rate g/h")
    for ph in PHASES:
        g = df[df.phase == ph]
        if g.empty:
            continue
        aim, lo, hi = recipe[ph]
        dur = g.h.max() - g.h.min()
        rate = -np.polyfit(g.h, g.weight_g, 1)[0] if len(g) > 30 else float("nan")
        cap = f"/{caps[ph]:.0f}" if ph in caps else ""
        say(f"{ph:12s} {dur:5.1f}  {g.temp_c.mean():5.1f} ({aim:4.1f})  {((g.temp_c - aim).abs() < 0.5).mean() * 100:5.0f} %"
            f"   {g.rh_pct.mean():4.1f} ({lo:.0f}-{hi:.0f})  {((g.rh_pct >= lo) & (g.rh_pct <= hi)).mean() * 100:5.0f} %"
            f"   {g.fan_pct.mean():3.0f}{cap:4s}   {g.heater_pct.mean():5.0f}     {rate:5.1f}")

    # ---- warnings ----
    tokens = {}
    for note in df.note.fillna(""):
        for t in set(note.split()):
            if t.isupper() and "_" in t:
                tokens[t] = tokens.get(t, 0) + 1
    say("\nWarnings, share of the batch: " + ", ".join(f"{k} {v / len(df) * 100:.0f} %" for k, v in sorted(tokens.items())))

    # ---- the drying curve: W(t) = W_inf + A exp(-(t - t0)/tau), Drying 2 onwards, before any step ----
    fit_end = steps[0][0] - 0.05 if steps else run.h.max()
    fd = df[(df.phase.isin(["DRYING 2", "FINISHING"])) & (df.h > df[df.phase == "DRYING 2"].h.min() + 2) & (df.h < fit_end)]
    t0 = fd.h.iloc[0]
    model = lambda t, winf, a, tau: winf + a * np.exp(-(t - t0) / tau)
    p, _ = curve_fit(model, fd.h, fd.weight_g, p0=(fd.weight_g.min() * 0.9, fd.weight_g.iloc[0] - fd.weight_g.min(), 30))
    resid = (fd.weight_g - model(fd.h, *p)).std()
    limit = (1 - p[0] / start_g) * 100
    say(f"\nDrying fit ({t0:.0f}-{fit_end:.0f} h): weight heads for {p[0]:.0f} g = {limit:.1f} % lost, time constant {p[2]:.0f} h "
        f"(fits to +-{resid:.1f} g).")
    if p[0] > target_g:
        say(f"  The target ({target_g:.0f} g) is BELOW that limit: in this air the batch would never have reached "
            f"{args.target:.0f} %. Drier air (or a lower target) is needed.")
    else:
        t_hit = t0 - p[2] * np.log((target_g - p[0]) / p[1])
        say(f"  The target would be reached at about {t_hit:.0f} h.")

    # ---- energy ----
    kwh = (df.heater_pct / 100 * HEATER_W * df.batch_s.diff().fillna(60)).sum() / 3.6e6
    say(f"\nHeater energy: {kwh:.2f} kWh (60 W pads; the fan adds well under 0.5 kWh).")
    summary = "\n".join(lines)
    print(summary)
    path.with_name(path.stem + "_summary.txt").write_text(summary + "\n", encoding="utf-8")

    # ---- the chart: small multiples sharing the time axis ----
    plt.rcParams.update({"font.size": 9, "axes.edgecolor": LINE, "axes.labelcolor": MUTED, "xtick.color": MUTED,
                         "ytick.color": MUTED, "axes.spines.top": False, "axes.spines.right": False,
                         "axes.grid": True, "grid.color": LINE, "grid.linewidth": 0.6, "axes.titlesize": 10,
                         "axes.titleweight": "bold", "axes.titlelocation": "left"})
    fig, ax = plt.subplots(6, 1, figsize=(11, 15), sharex=True,
                           gridspec_kw={"height_ratios": [2.2, 1.3, 0.9, 1.3, 0.9, 1.1]})
    dry = df[(df.phase != "DONE") & (df.h < end_h)]   # the rate stops before any weight step: that isn't drying
    hourly = dry.groupby(np.floor(dry.h)).agg(h=("h", "mean"), w=("weight_g", "median"))
    rate = -hourly.w.diff()

    for a in ax:   # phase stripes
        for i, ph in enumerate(PHASES):
            g = df[df.phase == ph]
            if not g.empty and i % 2 == 0:
                a.axvspan(g.h.min(), g.h.max(), color=SHADE, lw=0, zorder=0)
    for ph in PHASES:
        g = df[df.phase == ph]
        if not g.empty:
            ax[0].text((g.h.min() + g.h.max()) / 2, 1.02, ph.title(), transform=ax[0].get_xaxis_transform(),
                       ha="center", va="bottom", color=MUTED, fontsize=8)

    def step_line(a, values, label):
        for ph in PHASES:
            g = df[df.phase == ph]
            if not g.empty:
                a.hlines(values[ph], g.h.min(), g.h.max(), colors=MUTED, linestyles="--", lw=1)
        a.text(0.995, 0.96, label, transform=a.transAxes, ha="right", va="top", color=MUTED, fontsize=8)

    # 1. weight
    a = ax[0]
    a.plot(run.h, run.weight_g, color=MEAT, lw=1.6)
    tt = np.linspace(t0, max(run.h.max(), fit_end) + 25, 300)
    a.plot(tt, model(tt, *p), color=INK, lw=1, ls=":")
    a.axhline(p[0], color=INK, lw=0.8, ls=":")
    a.text(tt[-1], p[0], f" heads for {p[0]:.0f} g ({limit:.0f} %)", va="bottom", ha="right", fontsize=8, color=INK)
    a.axhline(target_g, color=OK, lw=1, ls="--")
    a.text(tt[-1], target_g, f" target {target_g:.0f} g ({args.target:.0f} %)", va="top", ha="right", fontsize=8, color=OK)
    for h, before, after in steps:
        a.annotate(f"{after - before:+.0f} g\n(taken off)" if after < before else f"{after - before:+.0f} g",
                   xy=(h, after), xytext=(h - 14, after - 40), fontsize=8, color=INK,
                   arrowprops=dict(arrowstyle="->", color=MUTED, lw=0.8))
    a.set_ylabel("g")
    a.set_title("Meat weight, with the drying fit (dotted) and the target", pad=18)

    # 2. temperature
    a = ax[1]
    a.plot(df.h, df.temp_c, color=HEAT, lw=1.2)
    if "aim_c" in df and df.aim_c.notna().any():   # v1.2.0 logs the aim it really used, shift included
        a.plot(df.h, df.aim_c, color=MUTED, lw=1, ls="--")
        a.text(0.995, 0.96, "dashed: aim (shift included)", transform=a.transAxes, ha="right", va="top", color=MUTED, fontsize=8)
    else:
        step_line(a, {k: v[0] for k, v in recipe.items()}, "dashed: aim")
    a.set_ylabel("°C")
    a.set_title("Air temperature")

    # 3. heater
    a = ax[2]
    a.fill_between(df.h, df.heater_pct.rolling(10, center=True, min_periods=1).mean(), color=HEAT, alpha=0.35, lw=0)
    a.axhline(60, color=MUTED, lw=0.8, ls="--")
    a.text(0.995, 0.96, "dashed: 60 % = no time limit", transform=a.transAxes, ha="right", va="top", color=MUTED, fontsize=8)
    a.set_ylim(0, 100)
    a.set_ylabel("%")
    a.set_title("Heater (10-min average)")

    # 4. humidity
    a = ax[3]
    for ph in PHASES:
        g = df[df.phase == ph]
        if not g.empty:
            a.fill_between([g.h.min(), g.h.max()], recipe[ph][1], recipe[ph][2], facecolor=COOL, alpha=0.22,
                           edgecolor=COOL, lw=0.8)
    a.plot(df.h, df.rh_pct, color=COOL, lw=1.2)
    a.text(0.995, 0.96, "shaded: the band it aims for", transform=a.transAxes, ha="right", va="top", color=MUTED, fontsize=8)
    a.set_ylabel("% RH")
    a.set_title("Humidity")

    # 5. fan
    a = ax[4]
    a.plot(df.h, df.fan_pct, color=COOL, lw=1.2)
    if caps:
        step_line(a, caps, "dashed: the fan's ceiling then")
    a.set_ylim(0, 105)
    a.set_ylabel("%")
    a.set_title("Fan")

    # 6. drying rate
    a = ax[5]
    a.bar(hourly.h, rate, width=0.8, color=MEAT, alpha=0.75, lw=0)
    a.set_ylim(0, max(5, np.nanpercentile(rate, 98) * 1.15))
    a.set_ylabel("g/h")
    a.set_title("Drying rate (weight lost per hour)")
    a.set_xlabel("hours since START")

    fig.tight_layout(h_pad=1.2)
    out = path.with_name(path.stem + "_analysis.png")
    fig.savefig(out, dpi=130)
    print(f"\nSaved {out.name} and {path.stem}_summary.txt next to the log.")


if __name__ == "__main__":
    main()
