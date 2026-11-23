"""
Smart Biltong Box - design calculations.
Version 3 (2026-11-09): INDOORS ONLY, 2.5 kg of traditional South African strips,
front door, fan + electronics on the roof, one bar load cell under the roof.

Run:  python design/box_calcs.py
Every assumption is a named constant at the top, so you can change one and re-run.
Results are explained in design/DESIGN_CALCS.md.
"""
import math

# ---------------------------------------------------------------- physical constants
P_ATM = 101325.0          # Pa
CP_DA = 1006.0            # J/kg.K   dry air
CP_V = 1860.0             # J/kg.K   water vapour
CP_W = 4186.0             # J/kg.K   liquid water
H_FG0 = 2501e3            # J/kg     latent heat at 0 C
R_DA = 287.05             # J/kg.K
G = 9.81

# ---------------------------------------------------------------- meat (traditional SA strips)
MEAT_KG = 2.5
STRIP = dict(thick=0.025, wide=0.060, long=0.300)   # m: 2.5 x 6 x 30 cm = a big strip
STRIP_TYP_KG = 0.25                                 # typical strip
STRIP_BIG_KG = STRIP["thick"] * STRIP["wide"] * STRIP["long"] * 1060   # density ~1060 kg/m3
RODS, HOOKS_PER_ROD = 3, 4
HOOK_PITCH = 0.085        # m along a rod  (60 mm strip + 25 mm gap)
ROD_PITCH = 0.110         # m between rods (a strip twisting side-on still leaves 50 mm)

# ---------------------------------------------------------------- box (inside, metres)
W, D, H = 0.400, 0.340, 0.680
T_PLY = 0.012
# heights from the floor up (mm), must add up to H
ZONES = [("heater bay (plate on 25 mm stand-offs, top of resistors at 43 mm)", 70),
         ("drip tray on 15x15 aluminium angle runners", 25),
         ("gap: strip tips to tray", 35),
         ("meat (strips up to 35 cm + stretch)", 400),
         ("hooks + rods", 50),
         ("load cell + rigid hanger bar under the roof", 100)]

# ---------------------------------------------------------------- drying assumptions
# Dry profile (worst case) removes 62 % of 2.5 kg = 1.55 kg over ~3-4 days.
# Best-estimate peak rates (one lab study: 50 % loss in 66 h at 35 C = ~19 g/h average).
# Check against the first real batch log (weight_g column) and re-run.
PHASES = {
    #  name        T_box  RH_box  evap g/h
    "P1 surface": (23.0, 0.60, 30.0),
    "P2 drying":  (28.0, 0.45, 20.0),
    "P3 finish":  (25.0, 0.50, 8.0),
}

# Indoor rooms only (pantry, laundry, spare room)
ROOMS = {
    "Cold room, winter (16C/60%)": (16.0, 0.60),
    "Cool room (18C/60%)":         (18.0, 0.60),
    "Typical room (20C/55%)":      (20.0, 0.55),
    "Warm room (22C/55%)":         (22.0, 0.55),
    "Summer room (26C/65%)":       (26.0, 0.65),
}
AIR_CAP = 10.0   # m3/h. Sanity rule 3: temperature beats humidity; the fan is capped here
                 # on damp days and RH runs a little above target instead.

# ---------------------------------------------------------------- walls (indoors = still air both sides)
R_SI = 0.13        # m2K/W inside surface
R_SO = 0.13        # m2K/W outside surface, still indoor air
K_PLY = 0.17       # W/mK, top of the measured 0.145-0.168 range (conservative)
K_XPS = 0.035      # W/mK, extruded polystyrene foam board
T_XPS = 0.020      # m
LEAK_BRIDGE = 1.15 # +15 % for the fan hole, vents, door gap, screws

# ---------------------------------------------------------------- electrical
V_NOM, V_LOW = 12.0, 11.4      # PSU nominal and worst-case (-5 %)
FAN_A, ELEC_A = 0.08, 0.15     # Arctic P8 PWM PST at full speed; ESP32 + HX711 + LEDs via buck
PSU_MAX_LOAD = 0.80            # run the brick at <= 80 % of its rating


# ================================================================= helpers
def p_ws(t):
    """Saturation vapour pressure over water, Pa (Buck/Magnus form)."""
    return 611.21 * math.exp((18.678 - t / 234.5) * (t / (257.14 + t)))


def w_of(t, rh):
    """Humidity ratio, kg water per kg dry air."""
    pw = rh * p_ws(t)
    return 0.622 * pw / (P_ATM - pw)


def rh_of(t, w):
    pw = w * P_ATM / (0.622 + w)
    return pw / p_ws(t)


def h_of(t, w):
    """Moist-air enthalpy, J/kg dry air."""
    return CP_DA * t + w * (H_FG0 + CP_V * t)


def rho(t, w):
    return P_ATM / (R_DA * (t + 273.15) * (1 + 1.608 * w)) * (1 + w)


def areas():
    a_in = 2 * (W * D + W * H + D * H)
    we, de, he = W + 2 * T_PLY, D + 2 * T_PLY, H + 2 * T_PLY
    a_out = 2 * (we * de + we * he + de * he)
    return a_in, a_out, (a_in + a_out) / 2


def u_value(insulated):
    r = R_SI + T_PLY / K_PLY + R_SO + (T_XPS / K_XPS if insulated else 0.0)
    return 1.0 / r


def ua_of(insulated):
    return u_value(insulated) * areas()[2] * LEAK_BRIDGE


def heat_needed(t_room, rh_room, t_box, rh_box, evap_gph, ua):
    """Heater power (W) and fan airflow (m3/h) to hold the box at t_box / rh_box.
    If the RH target needs more air than AIR_CAP (or is impossible), the fan is capped."""
    e = evap_gph / 1000 / 3600                 # kg/s
    w_in, w_out = w_of(t_room, rh_room), w_of(t_box, rh_box)
    capped = w_out <= w_in
    if not capped:
        m_da = e / (w_out - w_in)
        vol = m_da * (1 + w_out) / rho(t_box, w_out) * 3600
        capped = vol > AIR_CAP
    if capped:
        vol = AIR_CAP
        m_da = vol / 3600 * rho(t_box, w_in) / (1 + w_in)
        w_out = w_in + e / m_da
    q_air = m_da * (h_of(t_box, w_out) - h_of(t_room, w_in))
    q_wall = ua * (t_box - t_room)
    q = q_air + q_wall - e * CP_W * t_box      # water enters as liquid at box temp
    return dict(q=q, wall=q_wall, vent=m_da * CP_DA * (t_box - t_room),
                latent=q - q_wall - m_da * CP_DA * (t_box - t_room),
                vol=vol, capped=capped, rh_out=rh_of(t_box, w_out))


def beam_simple(load_n, span, i, c, e, point=True):
    """Simply supported beam: (deflection m, max stress Pa). Point load mid-span or UDL."""
    if point:
        m, d = load_n * span / 4, load_n * span**3 / (48 * e * i)
    else:
        m, d = load_n * span / 8, 5 * load_n * span**3 / (384 * e * i)
    return d, m * c / i


def section(t):
    print("\n" + "=" * 78 + "\n" + t + "\n" + "=" * 78)


# ================================================================= report
def main():
    a_in, a_out, a_mean = areas()

    section("1. MEAT AND BOX")
    hooks = RODS * HOOKS_PER_ROD
    print(f"Biggest strip {STRIP['thick']*100:.1f} x {STRIP['wide']*100:.0f} x {STRIP['long']*100:.0f} cm "
          f"= {STRIP_BIG_KG*1000:.0f} g. Typical {STRIP_TYP_KG*1000:.0f} g.")
    print(f"Hooks: {RODS} rods x {HOOKS_PER_ROD} = {hooks}. Typical strips: {hooks*STRIP_TYP_KG:.2f} kg, "
          f"all big strips: {hooks*STRIP_BIG_KG:.2f} kg -> capacity factor {hooks*STRIP_BIG_KG/MEAT_KG:.2f}")
    rod_len = (HOOKS_PER_ROD - 1) * HOOK_PITCH + STRIP["wide"] + 0.020   # hook span + end margins
    rack_w = rod_len + 2 * 0.012                      # 12 mm plywood rack ends
    rack_d = (RODS - 1) * ROD_PITCH + STRIP["wide"] + 0.020
    print(f"Hook span {rod_len*1000:.0f} mm, rack {rack_w*1000:.0f} W x {rack_d*1000:.0f} D mm -> "
          f"wall clearance {(W-rack_w)/2*1000:.0f} mm sides, {(D-rack_d)/2*1000:.0f} mm front/back")
    print(f"Inside  {W*1000:.0f} W x {D*1000:.0f} D x {H*1000:.0f} H mm = {W*D*H*1000:.1f} L")
    print(f"Outside {1000*(W+2*T_PLY):.0f} x {1000*(D+2*T_PLY):.0f} x {1000*(H+2*T_PLY):.0f} mm "
          f"(+40 mm each way with 20 mm foam)")
    z = 0
    for name, mm in ZONES:
        print(f"  {z:4d}-{z+mm:4d} mm  {name}")
        z += mm
    print(f"  zones total {z} mm vs inside height {H*1000:.0f} mm "
          f"{'OK' if abs(z - H*1000) < 1 else 'MISMATCH'}")

    section("2. WALL HEAT LOSS (indoors)")
    for ins in (False, True):
        print(f"{'20 mm foam + ply' if ins else 'bare 12 mm ply  '}: U = {u_value(ins):.2f} W/m2K, "
              f"UA = {ua_of(ins):.2f} W/K (mean area {a_mean:.2f} m2, x{LEAK_BRIDGE} for leaks)")

    section("3. HEAT + AIRFLOW NEEDED, per room and phase")
    worst_air = 0.0
    for ins in (False, True):
        ua = ua_of(ins)
        print(f"\n--- {'INSULATED' if ins else 'BARE PLYWOOD'} ---")
        print(f"{'room':28s} {'phase':11s} {'heat W':>6s} {'wall':>5s} {'vent':>5s} {'latent':>6s} "
              f"{'fan m3/h':>8s}")
        for rname, (tr, rhr) in ROOMS.items():
            for pname, (tb, rhb, ev) in PHASES.items():
                if tr >= tb:
                    print(f"{rname:28s} {pname:11s}   room is warmer than target: heater off")
                    continue
                r = heat_needed(tr, rhr, tb, rhb, ev, ua)
                note = f"  capped, RH {r['rh_out']*100:.0f} %" if r["capped"] else ""
                print(f"{rname:28s} {pname:11s} {r['q']:6.1f} {r['wall']:5.1f} {r['vent']:5.1f} "
                      f"{r['latent']:6.1f} {r['vol']:8.1f}{note}")
                worst_air = max(worst_air, r["vol"])

    section("4. HEATER OPTIONS (resistors in parallel on an aluminium plate)")
    lat = PHASES["P2 drying"][2] / 1000 / 3600 * 2.43e6
    options = [("3 x 15R", 15.0, 3), ("4 x 15R", 15.0, 4), ("3 x 10R", 10.0, 3), ("4 x 10R", 10.0, 4)]
    for name, r_each, n in options:
        r = r_each / n
        p_nom, p_low = V_NOM**2 / r, V_LOW**2 / r
        amps = V_NOM / r + FAN_A + ELEC_A
        print(f"{name}: {r:.2f} ohm, {p_nom:5.1f} W ({p_low:4.1f} W at {V_LOW} V), heater {V_NOM/r:.1f} A, "
              f"whole box {amps:.2f} A, {p_nom/n:4.1f} W per resistor")
        for ins in (True, False):
            # lift in phase P2 with the fan at the airflow P2 needs in a 20 C room
            vol = heat_needed(20, 0.55, 28, 0.45, PHASES["P2 drying"][2], ua_of(ins))["vol"]
            m_cp = vol / 3600 * 1.17 * 1010
            lift = (p_low - lat) / (ua_of(ins) + m_cp)
            print(f"    {'insulated' if ins else 'bare     '}: lift {lift:4.1f} K -> holds 28 C down to a "
                  f"{28-lift:4.1f} C room; in a 16 C room the box sits at {min(28, 16+lift):4.1f} C")

    print("\nPlate temperature at full power (free convection 7 + radiation 7.3 W/m2K, both faces):")
    for side in (0.15, 0.20):
        for p in (38.4, 57.6):
            dt = p / (14.3 * 2 * side * side)
            print(f"  {side*1000:.0f} mm plate, {p:4.1f} W: {dt:4.0f} K above box air -> ~{28+dt:3.0f} C")

    print("\nFail-ON (MOSFET shorted, software dead), warm 26 C room: box air = room + P/UA")
    for p in (38.4, 57.6):
        for ins in (True, False):
            print(f"  {p:4.1f} W {'insulated' if ins else 'bare     '}: {26 + p/ua_of(ins):5.1f} C"
                  f"  -> the 45 C air cut-off {'IS needed' if 26 + p/ua_of(ins) > 45 else 'not reached'}")

    cap = MEAT_KG * 3500 + a_out * T_PLY * 650 * 0.5 * 1600 + 1.0 * 500
    for p, ins in ((38.4, True), (38.4, False)):
        ua = ua_of(ins)
        t_max = 18 + V_LOW**2 / (15 / 4) / ua
        if t_max > 23:
            tau = cap / ua
            t = -tau * math.log(1 - (23 - 18) / (t_max - 18))
            print(f"Warm-up 18 -> 23 C, {p} W {'insulated' if ins else 'bare'}: ~{t/3600:.1f} h")

    section("5. FAN (roof, blowing up)")
    SF_AIR = 1.5
    need = max(worst_air, AIR_CAP) * SF_AIR
    print(f"Most airflow needed: {max(worst_air, AIR_CAP):.1f} m3/h x SF {SF_AIR} = {need:.1f} m3/h")
    a_fan = math.pi / 4 * (0.076**2 - 0.030**2)
    k_screen = lambda phi: 1.3 * (1 - phi) + (1 / phi - 1) ** 2
    a_in_gross = 4 * 0.120 * 0.030                  # 2 slots per side, 120 x 30 mm
    a_out_screen = 0.120 * 0.120                    # screen over a 120 x 120 roof opening

    def system_dp(q_m3h):
        q, rho_a = q_m3h / 3600, 1.18
        dyn = lambda a: 0.5 * rho_a * (q / a) ** 2
        return ((1.5 + k_screen(0.6)) * dyn(a_in_gross) + k_screen(0.6) * dyn(a_out_screen)
                + 0.8 * dyn(a_fan))

    for fname, qmax, pmax in (("Arctic P8 PWM PST", 40.3, 18.6), ("Arctic P8 Max", 68.0, 52.0)):
        lo, hi = 0.0, qmax
        for _ in range(60):
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if pmax * (1 - mid / qmax) > system_dp(mid) else (lo, mid)
        print(f"{fname:18s}: operating point {lo:5.1f} m3/h at {system_dp(lo):4.1f} Pa "
              f"[{'OK' if lo >= need else 'short'}]")
    print(f"Intake slots: 4 x 120 x 30 mm = {a_in_gross*1e4:.0f} cm2 gross "
          f"({a_in_gross/a_fan:.1f}x the fan's blade area)")

    section("6. STRUCTURE")
    e_ss, sy_ss = 193e9, 205e6
    span = rod_len + 0.012
    load = HOOKS_PER_ROD * STRIP_BIG_KG * G
    for d in (0.006, 0.008):
        i, c = math.pi * d**4 / 64, d / 2
        dfl, sig = beam_simple(load, span, i, c, e_ss, point=False)
        print(f"Rod {d*1000:.0f} mm 304SS, span {span*1000:.0f} mm, {load/G:.2f} kg spread: "
              f"deflection {dfl*1000:.2f} mm, stress {sig/1e6:4.1f} MPa, SF {sy_ss/sig:4.1f}")

    rack_kg = 1.1                                  # rack 0.8 + rigid hanger bar and bolt 0.3
    static_kg = rack_kg + hooks * STRIP_BIG_KG
    dyn_kg = 2 * static_kg
    print(f"Hanging load: rack {rack_kg} kg + all-big-strips {hooks*STRIP_BIG_KG:.2f} kg = {static_kg:.2f} kg; "
          f"x2 for pushing while hooking = {dyn_kg:.1f} kg")
    e_ply, s_ply = 8e9, 30e6                       # plywood bending modulus / strength
    b_eff = 0.20                                   # width of roof that carries the cell block
    i, c = b_eff * T_PLY**3 / 12, T_PLY / 2
    dfl, sig = beam_simple(dyn_kg * G, W + 2 * T_PLY, i, c, e_ply)
    print(f"Roof (12 mm ply, {b_eff*1000:.0f} mm strip, {dyn_kg:.1f} kg at mid-span): deflection {dfl*1000:.2f} mm, "
          f"stress {sig/1e6:4.1f} MPa, SF {s_ply/sig:4.1f}")

    # Rigid hanger bar: 20x20x1.6 aluminium square tube bolted at its centre to the cell's
    # free end; the rack's two end plates sit on its ends (square notches stop any tilt).
    # Each half is a cantilever carrying half the load at its tip.
    e_al, sy_al = 69e9, 150e6
    i_shs = (0.020**4 - 0.0168**4) / 12
    arm = (rack_w + 0.010) / 2
    p_end = dyn_kg / 2 * G
    m = p_end * arm
    print(f"Hanger bar 20x20x1.6 Al, {arm*1000:.0f} mm arms, {dyn_kg/2:.1f} kg at each end: "
          f"tip deflection {p_end*arm**3/(3*e_al*i_shs)*1000:.2f} mm, stress {m*0.010/i_shs/1e6:4.1f} MPa, "
          f"SF {sy_al/(m*0.010/i_shs):4.1f}")
    lop = 6 * STRIP_BIG_KG * G * 0.085
    push = 5 * G * 0.180
    print(f"Twisting load on the cell: one side only loaded {lop:.1f} Nm; a 5 kg hand push on a rack "
          f"corner {push:.1f} Nm -> hook strips on with the rack OUT of the box, on the bench")

    section("7. LOAD CELL (one straight bar cell under the roof)")
    excite, noise = 2.8, 50e-9          # V HX711 excitation on 3.3 V; V rms input noise
    for name, fs, mvv in (("bar 10 kg (with hook)", 10, 1.0), ("bar 20 kg + hanger bar", 20, 1.0),
                          ("4 x 50 kg under the box", 200, 1.0)):
        sens = mvv / 1000 * excite / fs
        print(f"{name:24s}: {sens*1e6:5.0f} uV/kg, noise {noise/sens*1000:4.2f} g rms, zero drift "
              f"{0.0005*fs*1000:4.0f} g / 10 C, safe overload {1.5*fs:4.0f} kg -> SF {1.5*fs/dyn_kg:4.1f}")
    loss = MEAT_KG * 0.52
    end_rate = PHASES["P3 finish"][2]          # g/h near the end of a batch
    print(f"Medium profile loses {loss*1000:.0f} g. Error on 'done' for a ~5 C swing, as % points of the "
          f"starting weight and as hours late/early at the end ({end_rate:.0f} g/h):")
    for name, err_g in (("one 20 kg bar cell, hanging (5 g drift)", 5),
                        ("4 x 50 kg under the box (50 g drift)", 50),
                        ("4 x 50 kg + drips sitting in the tray (50 + 100 g)", 150)):
        print(f"  {name:52s}: +-{err_g/(MEAT_KG*1000)*100:3.1f} points, +-{err_g/end_rate:4.1f} h")
    print("Note: % lost is a RATIO, so a constant sensitivity error (e.g. strips hung off-centre) cancels; "
          "only zero drift matters.")

    section("8. POWER SUPPLY / FUSE")
    for name, r in (("3 x 15R", 5.0), ("4 x 15R", 3.75), ("3 x 10R", 3.33), ("4 x 10R", 2.5)):
        amps = V_NOM / r + FAN_A + ELEC_A
        print(f"{name}: {amps:.2f} A total -> PSU >= {amps/PSU_MAX_LOAD:.1f} A, fuse ~{amps*1.35:.1f} A")


if __name__ == "__main__":
    main()
