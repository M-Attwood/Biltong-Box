"""Make realistic FAKE test logs, in exactly the box's CSV format.

Why: to prove analyse_test.py finds the right answer BEFORE trusting it with
real data. The fake box below has known numbers; the analysis should get them
back. You can also use it to try the whole PC side today, with no board.

    python make_fake_test.py                 -> fake_tune.csv, fake_check.csv, fake_quick.csv, fake_heat.csv
    python make_fake_test.py --cap 30        -> as if the heater cap were 30 %

The fake includes the awkward bits real data will have: a room that drifts,
sensor noise, a 25-minute power cut, and 3 minutes on USB power (fan stopped).
"""

import argparse
import math
import os

import numpy as np

from biltong_model import BoxModel, FirmwarePI, DT

# ---- The "true" fake box (the answers the analysis should find) ----
C_AIR, C_MASS = 500.0, 15000.0       # J/C: air + pads, and the heavy parts
H_COUPLE = 12.0                      # W/C between them
UA_WALLS = 7.5                       # W/C through the tub walls
UA_PER_FAN_PCT = 0.22                # W/C of extra air exchange per % of fan
P_MAX = 55.0                         # W at 100 % (supply sag: a bit under 60)

TRUE = BoxModel(b=P_MAX / 100.0 / C_AIR, g0=UA_WALLS / C_AIR, gf=UA_PER_FAN_PCT / C_AIR,
                h=H_COUPLE / C_AIR, c=H_COUPLE / C_MASS)

# A fake box shaped like the REAL one: fitted to the 2026-11-20 quick test plus
# the fan-90 % cool-down (lift ~4.1 C at 100 %, heavy parts ~12 min, air ~1 min),
# with a 5-minute pad warm-up lag (the data says "several minutes"; 300 s is mid-range).
REAL_LIKE = BoxModel(b=2.60e-4, g0=4.16e-3, gf=1.07e-4, h=8.38e-3, c=3.82e-3, tau_p=300.0)
BOXES = {"paper": TRUE, "real": REAL_LIKE}
# The empty scale: reads less when warmer (the 2026-11-20 quick test: -5.1 g per C,
# no lag), plus a slow creep. analyse_test.py should find these again.
SCALE_G_PER_C = -5.1
SCALE_CREEP_G_H = -0.5

# The same scripts as src/test_run.cpp: (name, minutes, kind, level, fan %).
# kind: "share" = heat at level x the cap, "pct" = heat at exactly level %, "aim" = the PI holds base + level x reach
TUNE_TEST = [("base", 15, "share", 0.0, 20), ("heat", 60, "share", 1.0, 20), ("fan", 30, "share", 1.0, 50),
             ("half", 30, "share", 0.5, 20), ("cool", 45, "share", 0.0, 20)]
CHECK_TEST = [("base", 15, "share", 0.0, 20), ("aim", 60, "aim", 0.6, 20), ("fan", 45, "aim", 0.6, 45),
              ("down", 45, "aim", 0.3, 20)]
QUICK_TEST = [("base", 5, "share", 0.0, 20), ("heat", 10, "share", 1.0, 20), ("aim", 10, "aim", 0.5, 20),
              ("cool", 5, "share", 0.0, 20)]


def heat_ramp(cap, start=20, step=10, step_min=1, base_min=2, cool_min=5):
    """The HEAT test: off, then 20 %, 30 % ... up to the cap, then off (like buildRamp() in test_run.cpp)."""
    steps = [("base", base_min, "share", 0.0, 20)]
    steps += [(f"{p}%", step_min, "pct", float(p), 20) for p in range(start, cap + 1, step)]
    return steps + [("cool", cool_min, "share", 0.0, 20)]

rng = np.random.default_rng(7)


def room_c(t_s):
    """A room that warms 1.2 C over 12.5 h, with a slow 0.3 C wobble on top."""
    h = t_s / 3600.0
    return 22.0 + 1.2 * h / 12.5 + 0.3 * math.sin(2 * math.pi * h / 6.0)


def rh_pct(ta, troom, rh_room=55.0):
    """Same water in the air, warmer air -> lower relative humidity."""
    psat = lambda t: 6.112 * math.exp(17.62 * t / (243.12 + t))
    return rh_room * psat(troom) / psat(ta)


def fmt(v, d):
    return "" if v is None or (isinstance(v, float) and math.isnan(v)) else f"{v:.{d}f}"


def make(program, script, cap, kp, ti_s, lift_at_100, power_cut_h=None, usb_peek_h=None, box=TRUE):
    lines = [f"# biltong test,program={program},heater_cap={cap},kp={kp:.2f},ti_s={ti_s:.0f},lift_at_100={lift_at_100:.2f}",
             "t_s,step,heater_cmd,heater_pct,fan_pct,rpm,temp_c,rh_pct,weight_g,aim_c,note"]
    reach = lift_at_100 * cap / 100.0
    x = box.start_state(room_c(0))
    t_log = 0          # what the box's clock says (stops during power cuts)
    t_real = 0.0       # what the room's clock says
    pi = FirmwarePI(kp, ti_s, 0.0, cap)
    heat_cmd = 0
    base_c, base_samples = float("nan"), []
    cut_done = peek_done = back_on_12v = False

    for i, (name, minutes, kind, level, fan) in enumerate(script):
        note = "start base" if i == 0 else name
        closed = kind == "aim"
        if closed:
            aim = base_c + level * reach
            if script[i - 1][2] != "aim":
                pi.start_from(heat_cmd)
        else:
            aim = float("nan")
            heat_cmd = min(int(level), cap) if kind == "pct" else int(math.floor(level * cap + 0.5))
        for k in range(int(minutes * 60 / DT)):
            # A power cut: no heat, no fan, the box's clock stops, then "resumed".
            if power_cut_h and not cut_done and t_log >= power_cut_h * 3600:
                cut_done = True
                for _ in range(int(25 * 60 / DT)):
                    Ad, Bd = box.matrices(0.0)
                    x = Ad @ x + Bd @ np.array([0.0, room_c(t_real)])
                    t_real += DT
                note = "resumed"
            # 3 minutes on USB: no 12 V, so the fan stops and the heater is blocked.
            # Each power swap is a reboot, so the log says "resumed" both times.
            on_usb = bool(usb_peek_h) and usb_peek_h * 3600 <= t_log < usb_peek_h * 3600 + 180
            if on_usb and not peek_done:
                peek_done = True
                note = "resumed"
            if peek_done and not on_usb and not back_on_12v:
                back_on_12v = True
                note = "resumed"

            if closed and not math.isnan(x[box.air]):
                heat_cmd = int(math.floor(pi.update(aim, x[box.air] + rng.normal(0, 0.006), DT, not on_usb) + 0.5))
            applied = 0 if on_usb else heat_cmd
            fan_real = 0.0 if on_usb else float(fan)
            rpm = 0 if on_usb else int(fan * 44 + rng.normal(0, 15))

            Ad, Bd = box.matrices(fan_real)
            x = Ad @ x + Bd @ np.array([applied, room_c(t_real)])
            t_real += DT
            t_log += int(DT)

            ta = x[box.air] + rng.normal(0, 0.006)                         # 10 x 1 s averages of a 0.02 C-noise sensor
            grams = (412.0 + SCALE_G_PER_C * (x[box.air] - 22.0)             # empty rack: drifts with the air...
                     + SCALE_CREEP_G_H * t_real / 3600.0 + rng.normal(0, 0.4))  # ...and creeps a little
            if i == 0 and k >= (minutes - min(10, minutes // 2)) * 60 / DT:   # same window as the firmware
                base_samples.append(ta)
            lines.append(f"{t_log},{i + 1},{heat_cmd},{applied},{fan},{rpm},"   # fan_pct = what it ASKED for
                         f"{ta:.2f},{rh_pct(ta, room_c(t_real)):.1f},{grams:.1f},{fmt(aim, 2)},{note}")
            note = ""
        if i == 0:
            base_c = float(np.mean(base_samples))
    lines.append(f"{t_log},,,,,,,,,,end")
    return lines


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--cap", type=int, default=100, help="heater cap %% the fake box runs with (default 100)")
    ap.add_argument("--kp", type=float, default=20.0, help="PI gain used in the fake check test")
    ap.add_argument("--ti", type=float, default=900.0, help="PI integral time (s) used in the fake check test")
    ap.add_argument("--out", default=".", help="folder for the CSV files")
    ap.add_argument("--box", choices=sorted(BOXES), default="real",
                    help="which fake box: 'real' = shaped like your box (default), 'paper' = the design estimate")
    a = ap.parse_args()
    box = BOXES[a.box]

    os.makedirs(a.out, exist_ok=True)
    tune_h = sum(step[1] for step in TUNE_TEST) / 60.0
    tune = make("tune", TUNE_TEST, a.cap, a.kp, a.ti, 4.5, power_cut_h=0.4 * tune_h, usb_peek_h=0.7 * tune_h, box=box)
    check = make("check", CHECK_TEST, a.cap, a.kp, a.ti, 4.5, box=box)
    quick = make("quick", QUICK_TEST, a.cap, a.kp, a.ti, 4.5, box=box)
    heat = make("heat", heat_ramp(a.cap), a.cap, a.kp, a.ti, 4.5, box=box)
    for name, lines in (("fake_tune.csv", tune), ("fake_check.csv", check), ("fake_quick.csv", quick),
                        ("fake_heat.csv", heat)):
        path = os.path.join(a.out, name)
        with open(path, "w", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
        print(f"wrote {path} ({len(lines)} lines)")

    lo, hi = box.time_constants(20)
    print(f"TRUE '{a.box}' fake box: lift at 100 % heat, fan 20 % = {box.lift(100, 20):.2f} C; "
          f"at fan 50 % = {box.lift(100, 50):.2f} C; pad lag {box.tau_p:.0f} s; time constants {lo:.0f} s "
          f"and {hi / 60:.1f} min; load-cell drift {SCALE_G_PER_C:+.1f} g/C, creep {SCALE_CREEP_G_H:+.1f} g/h")


if __name__ == "__main__":
    main()
