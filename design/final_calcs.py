"""
Smart Biltong Box - check numbers for the FINAL build (v5, 2026-11-09).
See design/FINAL_BUILD.md for the build itself.

Run:  python design/final_calcs.py

What it reuses from box_calcs.py (v3): the moist-air maths, the heat balance
(heat_needed), the drying-rate assumptions (PHASES), the rooms (ROOMS) and the
fan/screen pressure model. Only the box, heater, holes and rack change here.
Every assumption is a named constant below, so you can change one and re-run.
"""
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import box_calcs as bc  # noqa: E402  (reuse v3 physics)

# ---------------------------------------------------------------- the box: All Set 100 L tub, stood on its end
TUB_OUT = dict(h=0.750, w=0.520, d=0.380)   # m, Bunnings listing 0406871 (length becomes height)
TUB_IN = dict(h=0.690, w=0.450, d=0.345)    # m, ESTIMATE (walls taper) - measure yours
WALL_T, K_PP = 0.0025, 0.22                 # m, W/mK  polypropylene wall (assumed 2.5 mm)

# ---------------------------------------------------------------- heater: 4 x 1 ohm 50 W aluminium resistors in SERIES
R_EACH, N_RES = 1.0, 4
PLATE = dict(w=0.150, h=0.100)              # m, one Makera 3 mm plate per resistor
H_FRONT, H_BACK = 14.3, 8.0                 # W/m2K: open face; face 8 mm off the pine backboard
CUTOFF_TRIP, CUTOFF_TOL = 70.0, 5.0         # Jaycar ST3823, +-5 C at 32 V DC

# ---------------------------------------------------------------- electrical (on top of box_calcs FAN_A / ELEC_A)
RELAY_A_12V = 0.076 * 5 / 12 / 0.9          # 5 V relay coil + LED, seen at 12 V through a 90 % buck
PSU_A, BREAKER_A = 5.0, 5.0
RDS_ON = 0.012 / 2                          # ohm, 2 x AOD4184 in parallel at 3.3 V gate (conservative)

# ---------------------------------------------------------------- holes (72 mm from the downlight hole-saw set)
HOLE_D = 0.072
N_INTAKE = 2
SCREEN_OPEN = 0.60                          # open-area fraction of fibreglass fly screen

# ---------------------------------------------------------------- rack: one pine board + 12 screw-in 316 hooks
BOARD = dict(l=0.340, w=0.235, t=0.019)     # m
PINE_RHO = 500.0                            # kg/m3
HOOK_KG = 0.020
COL_X = (-0.120, -0.040, 0.040, 0.120)      # m, hook columns (left-right), 80 mm pitch
ROW_Y = (-0.090, 0.0, 0.090)                # m, hook rows (front-back), 90 mm pitch
TRAY = dict(l=0.325, w=0.262)               # m, Jumbuck foil tray (1132857)
HEATER_DEPTH = 0.045                        # m, backboard 19 + gap 8 + plate 3 + resistor body 15
BATTEN = dict(b=0.042, t=0.019, span=0.450)

# ---------------------------------------------------------------- load cell (Core CE08687 datasheet)
CELL_FS = 20.0
SAFE_OVERLOAD = 1.5 * CELL_FS               # "Overload capacity: 150% F.S"
ZERO_DRIFT_SPEC = 0.002                     # 0.2 % FS per 10 C (Core page) - DESIGN_CALCS assumed 0.0005
SWING_C = 5.0                               # temperature swing the cell sees between start and finish
COMP_RESIDUAL = 0.25                        # what is left after the step-11 temperature calibration


def section(t):
    print("\n" + "=" * 78 + "\n" + t + "\n" + "=" * 78)


def tub_ua():
    def area(d):
        return 2 * (d["h"] * d["w"] + d["h"] * d["d"] + d["w"] * d["d"])
    a_mean = (area(TUB_OUT) + area(TUB_IN)) / 2
    u = 1 / (bc.R_SI + WALL_T / K_PP + bc.R_SO)
    return u, a_mean, u * a_mean * bc.LEAK_BRIDGE


def box_temp_at_full_heat(t_room, rh_room, t_target, rh_target, evap, ua, p_heat):
    """Box temperature when the heater is pinned at 100 % (or the target, if it is reachable)."""
    q = lambda t: bc.heat_needed(t_room, rh_room, t, rh_target, evap, ua)["q"]
    if q(t_target) <= p_heat:
        return t_target, True
    lo, hi = t_room, t_target
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if q(mid) < p_heat else (lo, mid)
    return lo, False


def main():
    u, a_mean, ua = tub_ua()
    r_tot = R_EACH * N_RES
    p_nom, p_low = bc.V_NOM ** 2 / r_tot, bc.V_LOW ** 2 / r_tot
    i_heat = bc.V_NOM / r_tot

    section("1. HEAT LOSS OF THE BARE TUB")
    print(f"Wall U = {u:.2f} W/m2K, mean area {a_mean:.2f} m2, x{bc.LEAK_BRIDGE} for holes/lid seam "
          f"-> UA = {ua:.1f} W/K")
    print(f"Heater: {N_RES} x {R_EACH:.0f} ohm in series = {r_tot:.0f} ohm -> {p_nom:.1f} W at 12.0 V "
          f"({p_low:.1f} W at {bc.V_LOW} V), {i_heat:.2f} A, {p_nom / N_RES:.1f} W per resistor "
          f"({p_nom / N_RES / 50 * 100:.0f} % of its 50 W rating)")

    section("2. HEAT LIFT: box temperature with the heater at 100 % (worst-case supply)")
    print(f"{'room':28s} {'phase':11s} {'target':>6s} {'box':>6s} {'lift':>5s} {'fan m3/h':>8s} {'box RH':>6s}")
    for rname, (tr, rhr) in bc.ROOMS.items():
        for pname, (tb, rhb, ev) in bc.PHASES.items():
            if tr >= tb:
                print(f"{rname:28s} {pname:11s} {tb:6.1f}   room already warm enough: heater mostly off")
                continue
            t, ok = box_temp_at_full_heat(tr, rhr, tb, rhb, ev, ua, p_low)
            r = bc.heat_needed(tr, rhr, t, rhb, ev, ua)
            print(f"{rname:28s} {pname:11s} {tb:6.1f} {t:6.1f} {t - tr:5.1f} {r['vol']:8.1f} "
                  f"{r['rh_out'] * 100:5.0f}%{'  target held' if ok else ''}")
    print(f"(fan held at the {bc.AIR_CAP:.0f} m3/h cap from box_calcs; it can go to ~26 m3/h to pull RH "
          f"down further, at the cost of ~1 C)")

    section("3. STUCK-ON HEATER (MOSFET shorted, code dead) - box air, no meat")
    fan_full = 30.0 / 3600 * 1.17 * 1006           # W/K of a fan still running at ~30 m3/h
    for t_room in (26.0, 30.0):
        print(f"Room {t_room:.0f} C: fan stalled {t_room + p_nom / ua:5.1f} C | fan still running "
              f"{t_room + p_nom / (ua + fan_full):5.1f} C   (PLAN limit: never above 35 C)")
    print("-> no box-air cut-off needed: the bare tub cannot hold enough heat to get dangerous.")

    section("4. HEATER PLATE TEMPERATURE (each resistor on its own 100 x 150 x 3 mm plate)")
    a = PLATE["w"] * PLATE["h"]
    dt = (p_nom / N_RES) / (a * (H_FRONT + H_BACK))
    for t_box in (20.0, 28.0, 31.0):
        print(f"Box {t_box:4.1f} C -> plate ~{t_box + dt:4.0f} C, resistor body ~{t_box + dt + 4:4.0f} C")
    print(f"70 C cut-off trips between {CUTOFF_TRIP - CUTOFF_TOL:.0f} and {CUTOFF_TRIP + CUTOFF_TOL:.0f} C "
          f"-> margin at 28 C box: {CUTOFF_TRIP - CUTOFF_TOL - (28 + dt):.0f} K (it only opens if the "
          f"heater is covered or airflow is blocked)")

    section("5. FAN (Arctic P8 PWM PST on top, blowing up)")
    a_fan = math.pi / 4 * (0.076 ** 2 - 0.030 ** 2)
    a_hole = math.pi / 4 * HOLE_D ** 2
    k_scr = lambda phi: 1.3 * (1 - phi) + (1 / phi - 1) ** 2

    def system_dp(q_m3h):
        q, rho_a = q_m3h / 3600, 1.18
        dyn = lambda area: 0.5 * rho_a * (q / area) ** 2
        return ((1.5 + k_scr(SCREEN_OPEN)) * dyn(N_INTAKE * a_hole)
                + (1.0 + k_scr(SCREEN_OPEN)) * dyn(a_hole) + 0.8 * dyn(a_fan))

    need = max(bc.AIR_CAP, 10.0) * 1.5
    qmax, pmax = 40.3, 18.6                          # same P8 curve as box_calcs
    lo, hi = 0.0, qmax
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if pmax * (1 - mid / qmax) > system_dp(mid) else (lo, mid)
    print(f"Need {need:.0f} m3/h (10 m3/h x SF 1.5). Operating point {lo:.1f} m3/h at {system_dp(lo):.1f} Pa "
          f"-> {lo / need:.1f}x the need")
    print(f"Holes: {N_INTAKE} x {HOLE_D * 1000:.0f} mm intakes ({N_INTAKE * a_hole * 1e4:.0f} cm2) + "
          f"1 x {HOLE_D * 1000:.0f} mm exhaust, all fly-screened")

    section("6. LOAD CELL (one 20 kg bar cell, rack only)")
    board_kg = BOARD["l"] * BOARD["w"] * BOARD["t"] * PINE_RHO
    tare = board_kg + 12 * HOOK_KG + 0.05
    meat = 12 * bc.STRIP_BIG_KG
    static = tare + meat
    print(f"Rack: board {board_kg:.2f} kg + 12 hooks + bolts = {tare:.2f} kg; 12 big strips {meat:.2f} kg "
          f"-> {static:.2f} kg; x2 for hands while hanging strips = {2 * static:.1f} kg")
    print(f"Safe overload {SAFE_OVERLOAD:.0f} kg -> SF {SAFE_OVERLOAD / (2 * static):.1f}")
    drift_g = ZERO_DRIFT_SPEC * CELL_FS * 1000 * SWING_C / 10
    for name, g in (("Core datasheet worst case", drift_g),
                    ("DESIGN_CALCS assumption (0.05 % FS)", drift_g / 4),
                    ("worst case + step-11 temperature calibration", drift_g * COMP_RESIDUAL)):
        print(f"  {name:45s}: {g:4.0f} g over {SWING_C:.0f} C -> +-{g / (bc.MEAT_KG * 1000) * 100:.1f} points, "
              f"+-{g / bc.PHASES['P3 finish'][2] * 60:.0f} min")

    section("7. RACK, TRAY AND WALL CLEARANCES (plan view, mm)")
    x_out = max(abs(x) for x in COL_X) + bc.STRIP["wide"] / 2
    y_out = max(abs(y) for y in ROW_Y) + bc.STRIP["thick"] / 2
    print(f"Strip envelope {2 * x_out * 1000:.0f} W x {2 * y_out * 1000:.0f} D; "
          f"edge gaps {(COL_X[1] - COL_X[0] - bc.STRIP['wide']) * 1000:.0f} mm, "
          f"face gaps {(ROW_Y[1] - ROW_Y[0] - bc.STRIP['thick']) * 1000:.0f} mm")
    print(f"Board {BOARD['l'] * 1000:.0f} x {BOARD['w'] * 1000:.0f} in {TUB_IN['w'] * 1000:.0f} x "
          f"{TUB_IN['d'] * 1000:.0f} inside: {(TUB_IN['w'] - BOARD['l']) / 2 * 1000:.0f} mm each side, "
          f"{(TUB_IN['d'] - BOARD['w']) / 2 * 1000:.0f} mm front/back")
    print(f"Strips to side walls {(TUB_IN['w'] / 2 - x_out) * 1000:.0f} mm, to the door "
          f"{(TUB_IN['d'] / 2 - y_out) * 1000:.0f} mm, to the hot resistors "
          f"{(TUB_IN['d'] / 2 - HEATER_DEPTH - y_out) * 1000:.0f} mm")
    print(f"Tray {TRAY['l'] * 1000:.0f} x {TRAY['w'] * 1000:.0f} catches drips with "
          f"{(TRAY['l'] / 2 - x_out) * 1000:.0f} mm spare left/right, {(TRAY['w'] / 2 - y_out) * 1000:.0f} mm front/back")
    load = 2 * static * bc.G
    i = BATTEN["b"] * BATTEN["t"] ** 3 / 12
    dfl, sig = bc.beam_simple(load, BATTEN["span"], i, BATTEN["t"] / 2, 9e9)
    print(f"Top batten 42x19 flat, {BATTEN['span'] * 1000:.0f} mm span, {2 * static:.1f} kg mid: "
          f"deflection {dfl * 1000:.1f} mm, stress {sig / 1e6:.1f} MPa, SF {40e6 / sig:.0f} (pine ~40 MPa)")
    half = 6 * bc.STRIP_BIG_KG * bc.G * 2
    m = half * 0.08
    z = BOARD["w"] * BOARD["t"] ** 2 / 6
    print(f"Hook board 235x19 hung from its centre: {m:.1f} Nm per half (x2 dynamic) -> "
          f"{m / z / 1e6:.2f} MPa, SF {40e6 / (m / z):.0f}")

    section("8. POWER")
    total = i_heat + bc.FAN_A + bc.ELEC_A + RELAY_A_12V
    print(f"Heater {i_heat:.2f} A + fan {bc.FAN_A:.2f} + logic {bc.ELEC_A:.2f} + relay {RELAY_A_12V:.2f} "
          f"= {total:.2f} A -> {total / PSU_A * 100:.0f} % of the 12 V {PSU_A:.0f} A brick, "
          f"{total / BREAKER_A * 100:.0f} % of the {BREAKER_A:.0f} A breaker")
    print(f"MOSFET loss {i_heat ** 2 * RDS_ON:.2f} W (no heatsink). Relay contacts: {i_heat:.1f} A of 10 A at 28 V DC. "
          f"Cut-off switches only the relay coil: {0.076 * 1000:.0f} mA of its 100 mA DC rating.")


if __name__ == "__main__":
    main()
