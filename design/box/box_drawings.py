"""
Smart biltong box - WOODEN BOX v6 (2026-11-13): parameters, checks, wire schedule,
four drawing sheets (SVG, A3, mm) and the 3D render page.

Run:  python design/box/box_drawings.py
Writes BOX-01..04 *.svg, render.html and box_checks.txt next to this file.
Every dimension is a named constant below: change one and re-run.
"""
import html
import json
import math
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(HERE))
import box_calcs as bc      # noqa: E402  (v3 heat model)
import final_calcs as fc    # noqa: E402  (heater-flat-out solver)

# ------------------------------------------------------------------ parameters (mm)
T = 18                       # panel thickness (laminated pine)
PW = 405                     # stock panel width = box width = carcass depth
PL = 1200                    # stock panel length
H = 600                      # carcass height = half a panel
SEAL = 3                     # door seal when compressed
W_IN, D_IN, H_IN = PW - 2 * T, PW, H - 2 * T
D_OUT = PW + T + SEAL + T
XC = PW / 2                  # box centreline
HOLE = 76                    # vent hole saw
FAN, FAN_H, FAN_PITCH = 80, 25, 71.5
FAN_Y = D_IN - 60            # fan hole centre, from the carcass front
INTAKE_Y, INTAKE_Z = D_IN - 90, 130
RACK_SHIFT = 20
YC = D_IN / 2 - RACK_SHIFT   # rack centre, from the front
BOARD_W, BOARD_D = 330, 240
COLS, ROWS = (-120, -40, 40, 120), (-90, 0, 90)
CELL_L, CELL_T = 80, 12.7
SP_FIX = SP_FREE = 4         # one spacer nut per bolt (M5 nut 4 mm, M4 nut 3.2 mm)
HOOK_DROP = 70               # worst case: long-thread hook only screwed in 15 mm
STRIP_MAX, STRETCH = 350, 1.05
TRAY_L, TRAY_W, TRAY_H = 325, 262, 63          # foil drip tray
HTR_W, HTR_H, HTR_T, HTR_SP, HTR_Z0 = 330, 230, 20, 18, 80   # heater tray, spacer, height above floor
WIN_D, WIN_Z, ACR = 102, 250, 150              # window dia, centre below door top, acrylic square
LATCH_Z = (150, 450)
ENC = dict(w=197, d=112, h=63, y0=10)          # electronics enclosure on the roof
EX0 = XC - ENC["w"] / 2
C1_Y = 275                                     # cable hole C1 (centreline)
C2 = (T + 30, D_IN - 30)                       # cable hole C2 (rear-left corner)
SIDE_SCREW_Y = (50, 202, 355)

CELL_Y0 = YC - 7.5 - 5                         # front end of the load cell
FREE_HOLES = (YC - 7.5, YC + 7.5)
FIX_HOLES = (CELL_Y0 + CELL_L - 20, CELL_Y0 + CELL_L - 5)
Z_ROOF = H - T
Z_CELL_TOP = Z_ROOF - SP_FIX
Z_CELL_BOT = Z_CELL_TOP - CELL_T
Z_BOARD_TOP = Z_CELL_BOT - SP_FREE
Z_BOARD_BOT = Z_BOARD_TOP - T
Z_HOOK = Z_BOARD_BOT - HOOK_DROP
Z_STRIP_BOT = Z_HOOK - STRIP_MAX * STRETCH
GAP_TRAY = Z_STRIP_BOT - (T + TRAY_H)

K_PINE = 0.13                # W/mK radiata pine across the grain
P_HEAT = 60.0                # 2 x 30 W pads
R_HEAT = 2.4                 # ohm, two 4.8 ohm pads in parallel
BOUGHT_18AWG = 2000          # mm of each colour (2 packs FIT0585)

WOOD, ALU, MEAT, SEALC, PAD, ACRYL, PLAS = "#EBD9B4", "#D9DDE1", "#E8B9B0", "#3A3A3A", "#E8743B", "#CFE8F5", "#C9C9C6"
BLUE = "#1A4E8A"


# ================================================================== checks
def fan_point(hole_d=HOLE / 1000, n_in=2, phi=0.60):
    """Arctic P8 PWM PST against 2 screened intakes + 1 screened exhaust (same model as final_calcs)."""
    a_fan = math.pi / 4 * (0.076 ** 2 - 0.030 ** 2)
    a_h = math.pi / 4 * hole_d ** 2
    ks = 1.3 * (1 - phi) + (1 / phi - 1) ** 2

    def dp(q):
        qs = q / 3600
        dyn = lambda a: 0.5 * 1.18 * (qs / a) ** 2
        return (1.5 + ks) * dyn(n_in * a_h) + (1.0 + ks) * dyn(a_h) + 0.8 * dyn(a_fan)

    lo, hi = 0.0, 40.3
    for _ in range(60):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if 18.6 * (1 - mid / 40.3) > dp(mid) else (lo, mid)
    return lo


def cut(mm):
    """Cut length: routed path + 15 % slack, rounded up to 50 mm."""
    return int(math.ceil(mm * 1.15 / 50.0) * 50)


def wires():
    gy = ENC["y0"] + ENC["d"]                                     # enclosure rear face
    p_htr = 60 + 30 + abs(XC - 75 - C2[0]) + (C2[1] - gy) + T + (Z_ROOF - (T + HTR_Z0 + HTR_H / 2)) + 60
    p_sht = 17 + T + 5 + (C1_Y - gy) + 30 + 80
    p_reed = 44 + 51 + 30 + 100
    r_lc = (C1_Y - (CELL_Y0 + CELL_L)) + T + 5 + (C1_Y - gy) + 30 + 40
    r_fan = (FAN_Y - FAN / 2 - gy) + 30 + 60 + 10
    need = lambda mm: int(math.ceil(mm * 1.15 / 10.0) * 10)
    L_HTR, L_SHT, L_REED = cut(p_htr), cut(p_sht), cut(p_reed)
    rows = [
        ("W1-2", "J1B+ → F1 → X1.1", "+12V", "18 AWG red", "2 x 100"),
        ("W3", "J1B− → X2.1", "GND", "18 AWG black", "150"),
        ("W4", "X1.4 → U3 Supply+", "+12V", "18 AWG red", "100"),
        ("W5", "X2.4 → U3 Supply−", "GND", "18 AWG black", "100"),
        ("W6", "X1.2 → U2 IN+", "+12V", "18 AWG red", "100"),
        ("W7", "X2.2 → U2 IN−", "GND", "18 AWG black", "100"),
        ("W8", "U3 Load+ → HTR1 + HTR2 lead 1 (G2, C2)", "+12V", "18 AWG red", str(L_HTR)),
        ("W9", "U3 Load− → HTR1 + HTR2 lead 2 (G2, C2)", "HEATER_RTN", "18 AWG black", str(L_HTR)),
        ("W10-11", "U2 5V, − → U1 VCC, GND", "+5V, GND", "jumper", "2 x 150"),
        ("W12-13", "U1 IO18, GND → U3 Signal+, Signal−", "HEATER_EN", "jumper", "2 x 150"),
        ("W14-17", "U4 Vcc, GND, Dout, Sclk → U1 3V3, GND, IO34, IO19", "HX710", "jumper", "4 x 100"),
        ("W18-21", "U5 SHT41 → U1 3V3, GND, IO21, IO22 (C1, G3)", "I2C 0x44", "40 cm jumper / 22 AWG", f"4 x {L_SHT}"),
        ("W22-25", "U6 OLED → U1 3V3, GND, IO21, IO22", "I2C 0x3C", "jumper", "4 x 150"),
        ("W26-28", "S1 reed → U1 3V3, GND, IO36 (G5)", "DOOR", "jumper", f"3 x {L_REED}"),
        ("W29-30", "M1 pin 3, 4 → U1 IO35, IO23", "tach, PWM", "jumper", "2 x 150"),
        ("W31-32", "M1 pin 2, 1 → X1.3, X2.3", "+12V, GND", "jumper (0.1 A)", "2 x 150"),
        ("W33-38", "U1 IO25, 26, 14, 13, 4, 2 → R1-R6 → D1-D6", "LEDs", "jumper", "6 x 150"),
        ("W39", "D1-D6 cathodes + SW1 → U1 GND (daisy chain)", "GND", "jumper", "250"),
        ("W40", "U1 IO15 → SW1", "BTN", "jumper", "150"),
    ]
    own = [
        ("M1", "fan's own lead: fan → G4 → header", "4-pin", "as supplied (~400)", f"needs {need(r_fan)}"),
        ("LC1", "load cell's own lead: cell → C1 → G3 → U4", "bridge", "as supplied", f"needs {need(r_lc)}"),
        ("HTR", "pad leads, joined to W8/W9 beside the tray", "", "as supplied (200)", "-"),
        ("PS1", "supply lead → J1A (XT30 female)", "12 V", "as supplied", "-"),
    ]
    red = 100 + 100 + 100 + 100 + L_HTR
    black = 150 + 100 + 100 + L_HTR
    return dict(rows=rows, own=own, red=red, black=black, L_HTR=L_HTR, L_SHT=L_SHT, L_REED=L_REED,
                need_lc=need(r_lc), need_fan=need(r_fan))


def checks(W):
    out = []

    def chk(name, val, lim):
        ok = val >= lim
        out.append(f"{'OK  ' if ok else 'FAIL'} {name}: {val:.1f} mm (min {lim})")
        assert ok, name

    chk("gap from the longest strip to the drip-tray rim", GAP_TRAY, 20)
    chk("hook board to side walls", (W_IN - BOARD_W) / 2, 15)
    chk("strips to side walls", W_IN / 2 - (max(COLS) + 30), 25)
    chk("strips to the door", YC + min(ROWS) - 12.5, 50)
    chk("back row of strips to the heater tray", D_IN - HTR_SP - HTR_T - (YC + max(ROWS) + 12.5), 60)
    chk("fan hole to the roof's rear edge", D_IN - FAN_Y - HOLE / 2, 15)
    chk("cable hole C1 to the load cell", C1_Y - 5 - (CELL_Y0 + CELL_L), 10)
    chk("cable hole C1 to the fan hole", FAN_Y - HOLE / 2 - (C1_Y + 5), 10)
    chk("intake hole above the drip-tray rim", INTAKE_Z - T - HOLE / 2 - TRAY_H, 5)
    chk("intake hole in front of the heater tray", D_IN - HTR_SP - HTR_T - (INTAKE_Y + HOLE / 2), 5)
    chk("load-cell bolts clear of the enclosure", FIX_HOLES[0] - 4 - (ENC["y0"] + ENC["d"]), 20)
    chk("drip tray fits the width", W_IN - TRAY_L, 20)
    chk("18 AWG red left over", BOUGHT_18AWG - W["red"], 0)
    chk("18 AWG black left over", BOUGHT_18AWG - W["black"], 0)

    # ---- heat and air (reuses box_calcs / final_calcs)
    a_in = 2 * (W_IN * D_IN + W_IN * H_IN + D_IN * H_IN) / 1e6
    d_ext = PW + 2 * T
    a_out = 2 * (PW * d_ext + PW * H + d_ext * H) / 1e6
    u = 1 / (bc.R_SI + T / 1000 / K_PINE + bc.R_SO)
    ua = u * (a_in + a_out) / 2 * bc.LEAK_BRIDGE
    p_low = bc.V_LOW ** 2 / R_HEAT
    q = fan_point()
    info = [f"INFO inside {W_IN} x {D_IN} x {H_IN} mm = {W_IN * D_IN * H_IN / 1e6:.0f} L, outside {PW} x {D_OUT} x {H} mm",
            f"INFO heat loss UA = {ua:.1f} W/K (18 mm pine, U = {u:.2f} W/m2K)"]
    for room, rh in ((16, 0.60), (20, 0.55), (26, 0.65)):
        t, ok = fc.box_temp_at_full_heat(room, rh, 28.0, 0.45, 20.0, ua, p_low)
        info.append(f"INFO {room} C room, main drying, heater flat out: box {t:.1f} C{' (28 C target held)' if ok else ''}")
    fan_wk = q / 3600 * 1.17 * 1006
    info.append(f"INFO heater stuck on, 26 C room, empty box: fan dead {26 + P_HEAT / ua:.0f} C, fan running {26 + P_HEAT / (ua + fan_wk):.0f} C")
    info.append(f"INFO fan through 2 x {HOLE} mm intakes + {HOLE} mm exhaust, all screened: {q:.0f} m3/h (need 15)")
    rack = BOARD_W * BOARD_D * T / 1e9 * 500 + 12 * 0.03 + 0.05
    full = rack + 12 * bc.STRIP_BIG_KG
    info.append(f"INFO rack {rack:.2f} kg + 12 big strips = {full:.1f} kg; 10 kg cell safe to 15 kg "
                f"(SF {15 / full:.1f} static, {15 / (2 * full):.1f} if you lean on it: hang strips gently)")
    info.append(f"INFO 18 AWG needed: red {W['red']} mm, black {W['black']} mm (bought {BOUGHT_18AWG} each)")
    info.append(f"INFO cut lengths: heater pair {W['L_HTR']} mm each, SHT41 {W['L_SHT']} mm x 4, reed {W['L_REED']} mm x 3; "
                f"load-cell lead must reach {W['need_lc']} mm, fan lead {W['need_fan']} mm")
    return out + info


# ================================================================== SVG drawing helpers
CSS = """<style>
.o{stroke:#111;stroke-width:.45;fill:none}.t{stroke:#111;stroke-width:.2;fill:none}
.h{stroke:#111;stroke-width:.2;stroke-dasharray:1.6 .9;fill:none}
.c{stroke:#555;stroke-width:.13;stroke-dasharray:5 1 1 1;fill:none}
.d{stroke:#1A4E8A;stroke-width:.15;fill:none}
.p12{stroke:#C62828;stroke-width:.8;fill:none}.gnd{stroke:#212121;stroke-width:.8;fill:none}
.sig{stroke:#1565C0;stroke-width:.5;fill:none}.i2c{stroke:#6A1B9A;stroke-width:.5;fill:none}.lc{stroke:#2E7D32;stroke-width:.5;fill:none}
text{font-family:Arial,Helvetica,sans-serif}
</style>"""


def esc(s):
    return html.escape(str(s), quote=True)


def fmt(v):
    return str(int(round(v))) if abs(v - round(v)) < 0.05 else f"{v:.1f}"


class Sheet:
    def __init__(self, num, title, scale):
        self.num, self.title, self.scale = num, title, scale
        self.e, self.tb = [], []

    def add(self, s):
        self.e.append(s)

    def line(self, x1, y1, x2, y2, c="o"):
        self.add(f'<line class="{c}" x1="{x1:.2f}" y1="{y1:.2f}" x2="{x2:.2f}" y2="{y2:.2f}"/>')

    def rect(self, x, y, w, h, c="o", fill="none"):
        self.add(f'<rect class="{c}" x="{x:.2f}" y="{y:.2f}" width="{w:.2f}" height="{h:.2f}" style="fill:{fill}"/>')

    def circle(self, x, y, r, c="o", fill="none"):
        self.add(f'<circle class="{c}" cx="{x:.2f}" cy="{y:.2f}" r="{r:.2f}" style="fill:{fill}"/>')

    def polyline(self, pts, c="o"):
        self.add(f'<polyline class="{c}" points="{" ".join(f"{x:.2f},{y:.2f}" for x, y in pts)}"/>')

    def text(self, x, y, s, size=2.5, anchor="start", bold=False, rot=0, fill="#111", check=True):
        w, h = 0.56 * size * len(s), size
        if rot:
            y0 = {"start": y - w, "middle": y - w / 2, "end": y}[anchor]
            bb = (x - 0.8 * h, y0, x + 0.25 * h, y0 + w)
        else:
            x0 = {"start": x, "middle": x - w / 2, "end": x - w}[anchor]
            bb = (x0, y - 0.8 * h, x0 + w, y + 0.25 * h)
        if check:
            self.tb.append((bb, s))
        tr = f' transform="rotate({rot} {x:.2f} {y:.2f})"' if rot else ""
        fw = ' font-weight="bold"' if bold else ""
        self.add(f'<text x="{x:.2f}" y="{y:.2f}" font-size="{size}" text-anchor="{anchor}" fill="{fill}"{fw}{tr}>{esc(s)}</text>')

    def notes(self, x, y, lines, size=2.3, lh=3.7):
        for i, s in enumerate(lines):
            self.text(x, y + i * lh, s, size)

    def arrow(self, x, y, ang, fill=BLUE):
        a = math.radians(ang)
        L, wd = 1.9, 0.33
        bx, by = x - L * math.cos(a), y - L * math.sin(a)
        nx, ny = -math.sin(a) * L * wd, math.cos(a) * L * wd
        self.add(f'<polygon points="{x:.2f},{y:.2f} {bx + nx:.2f},{by + ny:.2f} {bx - nx:.2f},{by - ny:.2f}" fill="{fill}"/>')

    def dim_h(self, x1, x2, y_obj, y_dim, label):
        if x1 > x2:
            x1, x2 = x2, x1
        sg = 1 if y_dim > y_obj else -1
        for x in (x1, x2):
            self.line(x, y_obj + 0.8 * sg, x, y_dim + 1.0 * sg, "d")
        if x2 - x1 >= 7:
            self.line(x1, y_dim, x2, y_dim, "d")
            self.arrow(x1, y_dim, 180)
            self.arrow(x2, y_dim, 0)
            self.text((x1 + x2) / 2, y_dim - 0.7, label, 2.4, "middle", fill=BLUE)
        else:
            self.line(x1 - 4, y_dim, x2 + 4, y_dim, "d")
            self.arrow(x1, y_dim, 0)
            self.arrow(x2, y_dim, 180)
            self.text(x2 + 4.6, y_dim + 0.85, label, 2.4, "start", fill=BLUE)

    def dim_v(self, y1, y2, x_obj, x_dim, label):
        if y1 > y2:
            y1, y2 = y2, y1
        sg = 1 if x_dim > x_obj else -1
        for y in (y1, y2):
            self.line(x_obj + 0.8 * sg, y, x_dim + 1.0 * sg, y, "d")
        if y2 - y1 >= 7:
            self.line(x_dim, y1, x_dim, y2, "d")
            self.arrow(x_dim, y1, -90)
            self.arrow(x_dim, y2, 90)
            self.text(x_dim - 0.7, (y1 + y2) / 2, label, 2.4, "middle", rot=-90, fill=BLUE)
        else:
            self.line(x_dim, y1 - 4, x_dim, y2 + 4, "d")
            self.arrow(x_dim, y1, 90)
            self.arrow(x_dim, y2, -90)
            self.text(x_dim + 1.2 * sg, (y1 + y2) / 2 + 0.85, label, 2.4, "start" if sg > 0 else "end", fill=BLUE)

    def leader(self, x, y, tx, ty, s, size=2.5, anchor=None):
        self.line(x, y, tx, ty, "d")
        self.add(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="0.45" fill="{BLUE}"/>')
        anchor = anchor or ("start" if tx >= x else "end")
        self.text(tx + (0.8 if anchor == "start" else -0.8), ty + 0.85, s, size, anchor)

    def balloon(self, x, y, bx, by, n):
        d = math.hypot(bx - x, by - y) or 1
        r = 3.2
        self.line(x, y, bx - (bx - x) / d * r, by - (by - y) / d * r, "d")
        self.add(f'<circle cx="{x:.2f}" cy="{y:.2f}" r="0.45" fill="{BLUE}"/>')
        self.circle(bx, by, r, "t", "#fff")
        self.text(bx, by + 1.0, str(n), 2.8, "middle", bold=True)

    def centre(self, x, y, r):
        self.line(x - r - 2, y, x + r + 2, y, "c")
        self.line(x, y - r - 2, x, y + r + 2, "c")

    def screw(self, x, y):
        self.circle(x, y, 0.7, "t")
        self.line(x - 1.1, y, x + 1.1, y, "t")
        self.line(x, y - 1.1, x, y + 1.1, "t")

    def save(self, fname):
        self.rect(10, 10, 400, 277, "o")
        self.rect(290, 259, 120, 28, "o", "#fff")
        self.line(290, 268, 410, 268, "t")
        self.line(290, 277, 410, 277, "t")
        self.text(293, 265.3, "SMART BILTONG BOX - WOODEN BOX v6", 3, bold=True, check=False)
        self.text(293, 274.3, f"BOX-0{self.num}  {self.title}", 2.8, bold=True, check=False)
        self.text(293, 283.3, f"Sheet {self.num} of 4 - scale {self.scale} - dimensions in mm - 2026-11-13", 2.2, check=False)
        clash = [(a[1], b[1]) for i, a in enumerate(self.tb) for b in self.tb[i + 1:]
                 if a[0][0] < b[0][2] and b[0][0] < a[0][2] and a[0][1] < b[0][3] and b[0][1] < a[0][3]]
        svg = (f'<svg xmlns="http://www.w3.org/2000/svg" width="1587" height="1123" viewBox="0 0 420 297">'
               f'<title>BOX-0{self.num} {esc(self.title)}</title>{CSS}<rect width="420" height="297" fill="#fff"/>'
               f'{"".join(self.e)}</svg>\n')
        with open(os.path.join(HERE, fname), "w", encoding="utf-8") as f:
            f.write(svg)
        return clash


class View:
    """Maps real mm (u across, v up) onto the sheet."""

    def __init__(self, S, ox, oy, s):
        self.S, self.ox, self.oy, self.s = S, ox, oy, s

    def X(self, u):
        return self.ox + u * self.s

    def Y(self, v):
        return self.oy - v * self.s

    def rect(self, u, v, w, h, c="o", fill="none"):
        self.S.rect(self.X(u), self.Y(v + h), w * self.s, h * self.s, c, fill)

    def line(self, u1, v1, u2, v2, c="o"):
        self.S.line(self.X(u1), self.Y(v1), self.X(u2), self.Y(v2), c)

    def circle(self, u, v, r, c="o", fill="none"):
        self.S.circle(self.X(u), self.Y(v), r * self.s, c, fill)

    def centre(self, u, v, r):
        self.S.centre(self.X(u), self.Y(v), r * self.s)

    def dim_h(self, u1, u2, v_obj, off, label=None):
        self.S.dim_h(self.X(u1), self.X(u2), self.Y(v_obj), self.Y(v_obj) + off, label or fmt(abs(u2 - u1)))

    def dim_v(self, v1, v2, u_obj, off, label=None):
        self.S.dim_v(self.Y(v1), self.Y(v2), self.X(u_obj), self.X(u_obj) + off, label or fmt(abs(v2 - v1)))


# ================================================================== sheet 1: general arrangement
def sheet1():
    S = Sheet(1, "GENERAL ARRANGEMENT", "1:5")
    s = 0.2
    # ---------------- front view, door removed
    F = View(S, 40, 208, s)
    S.text(40, 64, "FRONT VIEW (door removed)", 3.2, bold=True)
    S.text(40, 68.5, "12 strips drawn at the 350 mm maximum length", 2.3)
    F.rect(0, 0, T, H, fill=WOOD)
    F.rect(PW - T, 0, T, H, fill=WOOD)
    F.rect(T, H - T, W_IN, T, fill=WOOD)
    F.rect(T, 0, W_IN, T, fill=WOOD)
    for x0 in (0, PW - T):
        F.line(x0, INTAKE_Z - HOLE / 2, x0 + T, INTAKE_Z - HOLE / 2, "h")
        F.line(x0, INTAKE_Z + HOLE / 2, x0 + T, INTAKE_Z + HOLE / 2, "h")
    F.rect(XC - HTR_W / 2, T + HTR_Z0, HTR_W, HTR_H, "h")
    F.rect(XC - CELL_T / 2, Z_CELL_BOT, CELL_T, CELL_T, fill=ALU)
    F.rect(XC - BOARD_W / 2, Z_BOARD_BOT, BOARD_W, T, fill=WOOD)
    for c in COLS:
        F.rect(XC + c - 30, Z_STRIP_BOT, 60, Z_HOOK + 12 - Z_STRIP_BOT, "t", MEAT)
        F.line(XC + c, Z_BOARD_BOT, XC + c, Z_HOOK, "o")
    F.rect(XC - TRAY_L / 2, T, TRAY_L, TRAY_H, fill=ALU)
    F.rect(EX0, H, ENC["w"], ENC["h"], fill=PLAS)
    F.rect(EX0 + 20, H + 28, 27, 16, "t", "#222")
    for i in range(6):
        F.circle(EX0 + 65 + 15 * i, H + 22, 2.5, "t", "#fff")
    F.circle(EX0 + 170, H + 34, 8, "t", "#fff")
    F.dim_h(T, PW - T, 0, 7)
    F.dim_h(0, PW, 0, 13)
    F.dim_v(T, H - T, 0, -7)
    F.dim_v(0, H, 0, -13)
    bx = 131
    S.balloon(F.X(EX0 + 185), F.Y(H + 45), bx, F.Y(H + 55), 10)
    S.balloon(F.X(330), F.Y(H - T / 2), bx, F.Y(H - 9), 2)
    S.balloon(F.X(XC + 150), F.Y(Z_BOARD_BOT + 9), bx, F.Y(520), 6)
    S.balloon(F.X(XC + 120), F.Y(Z_HOOK + 35), bx, F.Y(455), 8)
    S.balloon(F.X(PW - T / 2), F.Y(380), bx, F.Y(380), 1)
    S.balloon(F.X(XC + 160), F.Y(260), bx, F.Y(260), 11)
    S.balloon(F.X(XC + 150), F.Y(55), bx, F.Y(70), 12)
    S.balloon(F.X(330), F.Y(9), bx, F.Y(5), 3)

    # ---------------- section A-A (u = depth from the carcass front)
    A = View(S, 176, 208, s)
    S.text(160, 64, "SECTION A-A (centreline, front at left)", 3.2, bold=True)
    A.rect(0, H - T, FAN_Y - HOLE / 2, T, fill=WOOD)
    A.rect(FAN_Y + HOLE / 2, H - T, D_IN - FAN_Y - HOLE / 2, T, fill=WOOD)
    A.rect(0, 0, D_IN, T, fill=WOOD)
    A.rect(D_IN, 0, T, H, fill=WOOD)
    zw = H - WIN_Z
    A.rect(-SEAL - T, 0, T, zw - WIN_D / 2, fill=WOOD)
    A.rect(-SEAL - T, zw + WIN_D / 2, T, H - zw - WIN_D / 2, fill=WOOD)
    A.rect(-SEAL - T - 3, zw - ACR / 2, 3, ACR, "t", ACRYL)
    A.rect(-SEAL, H - 14, SEAL, 10, "t", SEALC)
    A.rect(-SEAL, 4, SEAL, 10, "t", SEALC)
    A.circle(INTAKE_Y, INTAKE_Z, HOLE / 2, "t")
    A.centre(INTAKE_Y, INTAKE_Z, HOLE / 2)
    A.rect(CELL_Y0, Z_CELL_BOT, CELL_L, CELL_T, fill=ALU)
    for y in FIX_HOLES:
        A.rect(y - 4, Z_CELL_TOP, 8, SP_FIX, "t", "#888")
    for y in FREE_HOLES:
        A.rect(y - 4, Z_BOARD_TOP, 8, SP_FREE, "t", "#888")
    A.rect(YC - BOARD_D / 2, Z_BOARD_BOT, BOARD_D, T, fill=WOOD)
    for r in ROWS:
        A.rect(YC + r - 12.5, Z_STRIP_BOT, 25, Z_HOOK + 12 - Z_STRIP_BOT, "t", MEAT)
        A.line(YC + r, Z_BOARD_BOT, YC + r, Z_HOOK, "o")
    zt = T + HTR_Z0
    A.rect(D_IN - HTR_SP, zt + 5, HTR_SP, 30, "t", WOOD)
    A.rect(D_IN - HTR_SP, zt + HTR_H - 35, HTR_SP, 30, "t", WOOD)
    A.rect(D_IN - HTR_SP - HTR_T, zt, HTR_T, HTR_H, fill=ALU)
    A.rect(D_IN - HTR_SP - HTR_T + 4, zt + 60, 5, 110, "t", PAD)
    A.rect(YC - TRAY_W / 2, T, TRAY_W, TRAY_H, fill=ALU)
    A.rect(FAN_Y - FAN / 2, H, FAN, FAN_H, fill=PLAS)
    A.rect(ENC["y0"], H, ENC["d"], ENC["h"], fill=PLAS)
    S.line(A.X(FAN_Y), A.Y(H + FAN_H + 6), A.X(FAN_Y), A.Y(H + FAN_H + 40), "sig")
    S.arrow(A.X(FAN_Y), A.Y(H + FAN_H + 40), -90, "#1565C0")
    S.text(A.X(FAN_Y) + 2, A.Y(H + FAN_H + 30), "air out", 2.3)
    A.dim_h(0, D_IN, 0, 7)
    A.dim_h(-SEAL - T, D_IN + T, 0, 13)
    A.dim_v(0, INTAKE_Z, D_IN + T, 7)
    lx, rx = 156, 277
    S.balloon(A.X(-SEAL / 2), A.Y(H - 9), lx, A.Y(H + 10), 16)
    S.balloon(A.X(-SEAL - T - 3), A.Y(zw + 40), lx, A.Y(zw + 40), 17)
    S.balloon(A.X(-SEAL - T / 2), A.Y(120), lx, A.Y(120), 5)
    S.balloon(A.X(FAN_Y + 30), A.Y(H + 12), rx, A.Y(H + 30), 9)
    S.balloon(A.X(CELL_Y0 + 60), A.Y(Z_CELL_BOT + 6), rx, A.Y(535), 7)
    S.balloon(A.X(D_IN + T / 2), A.Y(430), rx, A.Y(430), 4)
    S.balloon(A.X(D_IN - HTR_SP - 10), A.Y(250), rx, A.Y(250), 11)
    S.balloon(A.X(INTAKE_Y + 20), A.Y(INTAKE_Z + 20), rx, A.Y(170), 13)

    # ---------------- top view (front at the bottom)
    Pv = View(S, 296, 156, s)
    S.text(296, 64, "TOP VIEW", 3.2, bold=True)
    Pv.rect(0, 0, PW, D_IN, "o")
    Pv.rect(0, D_IN, PW, T, "o", WOOD)
    Pv.rect(0, -SEAL - T, PW, T, "o", WOOD)
    Pv.line(T, 0, T, D_IN, "h")
    Pv.line(PW - T, 0, PW - T, D_IN, "h")
    Pv.rect(EX0, ENC["y0"], ENC["w"], ENC["d"], "o", PLAS)
    Pv.rect(XC - FAN / 2, FAN_Y - FAN / 2, FAN, FAN, "o", PLAS)
    Pv.circle(XC, FAN_Y, HOLE / 2, "t", "#fff")
    Pv.centre(XC, FAN_Y, HOLE / 2)
    for y in FIX_HOLES:
        Pv.circle(XC, y, 4, "t", "#888")
    Pv.circle(XC, C1_Y, 5, "t", "#fff")
    Pv.circle(C2[0], C2[1], 5, "t", "#fff")
    S.text(Pv.X(XC) + 2.2, Pv.Y(C1_Y) + 0.8, "C1", 2.1)
    S.text(Pv.X(C2[0]) + 2.2, Pv.Y(C2[1]) + 0.8, "C2", 2.1)
    Pv.rect(PW - 75, 8, 30, 14, "t", "#7CB37C")
    Pv.rect(PW, 14, 8, 40, "t", ALU)
    Pv.circle(-3, -SEAL / 2, 3, "t", ALU)
    Pv.dim_h(0, PW, -SEAL - T, 8)
    Pv.dim_v(-SEAL - T, D_IN + T, PW, 17)
    S.balloon(Pv.X(-3), Pv.Y(-SEAL / 2), 285, 150, 14)
    S.balloon(Pv.X(PW + 8), Pv.Y(34), 388, 141, 15)
    S.balloon(Pv.X(PW - 55), Pv.Y(18), 388, 128, 18)

    # ---------------- parts list
    items = [("1", "Side P1, P2", "pine 18 x 405 x 600", "2"), ("2", "Roof P3", "pine 18 x 405 x 369", "1"),
             ("3", "Floor P4", "pine 18 x 405 x 369", "1"), ("4", "Back P5", "pine 18 x 405 x 600", "1"),
             ("5", "Door P6", "pine 18 x 405 x 600", "1"), ("6", "Hook board P7", "pine 18 x 330 x 240", "1"),
             ("7", "Load cell", "bar cell 80 x 12.7 x 12.7", "1"), ("8", "Hook", "316 stainless, screw-in", "12"),
             ("9", "Fan + fly screen", "80 x 80 x 25, 4-pin PWM", "1"), ("10", "Electronics box", "ABS 197 x 112 x 63", "1"),
             ("11", "Heater tray + 2 pads", "aluminium, about 330 x 230", "1"), ("12", "Drip tray", "foil 325 x 262 x 63", "1"),
             ("13", "Intake screen + guard", "fly screen + 80 mm guard", "2"), ("14", "Hinge", "continuous 610 x 27, cut to 600", "1"),
             ("15", "Toggle latch", "over-centre, 55 long", "2"), ("16", "Door seal", "EPDM D-seal 9 x 5.5, 2 m", "1"),
             ("17", "Window", "acrylic 150 x 150 x 3", "1"), ("18", "Door switch", "reed module + magnet", "1")]
    tx, ty = 290, 181
    S.text(tx + 2, ty, "No", 2.2, bold=True)
    S.text(tx + 10, ty, "Part", 2.2, bold=True)
    S.text(tx + 55, ty, "Material / size", 2.2, bold=True)
    S.text(tx + 118, ty, "Qty", 2.2, "end", bold=True)
    S.line(tx, ty + 1.3, 410, ty + 1.3, "t")
    for i, (n, p, m, q) in enumerate(items):
        y = ty + 5 + i * 3.95
        S.text(tx + 2, y, n, 2.2)
        S.text(tx + 10, y, p, 2.2)
        S.text(tx + 55, y, m, 2.2)
        S.text(tx + 118, y, q, 2.2, "end")
    S.notes(15, 234, [
        "1. Material: 18 mm laminated radiata pine panel, 1200 x 405 (3 panels). Inside 369 W x 405 D x 564 H, 84 L.",
        "2. All joints: PVA glue + 8G screws, pilot-drilled and countersunk. Tolerance +/- 1 mm.",
        "3. Finish: water-based clear polyurethane on every face and edge, before the seal, hinge and electronics go on.",
        "4. Hole positions: BOX-02. Rack, door seal, vents and window details: BOX-03. Electronics and wire lengths: BOX-04.",
        "5. Door: full overlay on a foam seal, continuous hinge on the left, two toggle latches on the right.",
    ])
    return S


# ================================================================== sheet 2: cut list and panel drilling
def sheet2():
    S = Sheet(2, "CUT LIST AND PANEL DRILLING", "1:6 (cutting 1:12, P7 1:4)")
    S.text(15, 22, "CUTTING DIAGRAM 1:12 - three panels 1200 x 405 x 18", 3, bold=True)
    k = 1 / 12
    panels = [("PANEL A", [("P1 side LH", 600), ("P2 side RH", 600)]),
              ("PANEL B", [("P5 back", 600), ("P6 door", 600)]),
              ("PANEL C", [("P3 roof", W_IN), ("P4 floor", W_IN), ("P7 blank", BOARD_W), ("offcut", PL - 2 * W_IN - BOARD_W)])]
    for i, (name, parts) in enumerate(panels):
        y0 = 34 + i * 50
        S.text(15, y0 - 2, name, 2.6, bold=True)
        S.rect(15, y0, PL * k, PW * k, "o", WOOD)
        x = 15
        for j, (lab, L) in enumerate(parts):
            if j:
                S.line(x, y0 - 1.5, x, y0 + PW * k + 1.5, "p12")
            S.text(x + L * k / 2, y0 + PW * k / 2 + 0.9, lab, 2.3, "middle")
            S.dim_h(x, x + L * k, y0 + PW * k, y0 + PW * k + 6, fmt(L))
            x += L * k
        if i == 0:
            S.dim_v(y0, y0 + PW * k, 15 + PL * k, 15 + PL * k + 6, "405")
    S.notes(15, 186, [
        "Red lines are saw cuts. Grain runs along the panel.",
        "1. Panels A and B: one cut each, in the middle.",
        "   Bunnings can make these two cuts for you.",
        "2. Panel C: cut P3 and P4 at 369, then P7 at 330.",
        "   Rip P7 down to 240 wide (one 330 mm cut).",
        "3. Offcut: four 30 x 30 heater spacer blocks.",
        "4. Factory edges go to the FRONT of P1-P4: they",
        "   are the door-seal face. Sawn ends go to the",
        "   bottom of P1, P2, P5, P6.",
        "5. The saw takes 1-2 mm: the halves come out",
        "   about 599 mm. That is fine.",
        "6. Every screw: 3 mm pilot, 4.5 mm clearance",
        "   hole in the outer part, countersink.",
    ], 2.4, 3.9)

    k6 = 1 / 6
    # ---------------- P1 side (outside face, front edge at the right)
    V1 = View(S, 140, 132, k6)
    S.text(140, 24, "P1 - LH SIDE, outside face (P2 = mirror)", 2.8, bold=True)
    V1.rect(0, 0, PW, H, "o")
    V1.circle(PW - INTAKE_Y, INTAKE_Z, HOLE / 2)
    V1.centre(PW - INTAKE_Y, INTAKE_Z, HOLE / 2)
    for zs in (9, H - 9):
        for yf in SIDE_SCREW_Y:
            S.screw(V1.X(PW - yf), V1.Y(zs))
    V1.dim_h(0, PW - INTAKE_Y, 0, 6)
    V1.dim_h(0, PW, 0, 12)
    V1.dim_v(0, INTAKE_Z, 0, -6)
    V1.dim_v(0, H, 0, -12)
    S.text(V1.X(10), V1.Y(330), "REAR", 2.2)
    S.text(V1.X(PW - 10), V1.Y(330), "FRONT", 2.2, "end")
    S.text(V1.X(PW - INTAKE_Y + 48), V1.Y(INTAKE_Z + 40), "Ø76 intake", 2.3)
    S.text(V1.X(XC), V1.Y(470), "Screws: 3 top + 3 bottom, 8G x 50,", 2.2, "middle")
    S.text(V1.X(XC), V1.Y(470) + 3.3, "9 from the end, at 50 / 202 / 355", 2.2, "middle")
    S.text(V1.X(XC), V1.Y(470) + 6.6, "from the front edge", 2.2, "middle")

    # ---------------- P3 roof (top face, front at the bottom)
    V3 = View(S, 238, 99.5, k6)
    S.text(238, 24, "P3 - ROOF, top face (P4 floor: same size, no holes)", 2.8, bold=True)
    V3.rect(0, 0, W_IN, D_IN)
    xc = W_IN / 2
    V3.rect(xc - ENC["w"] / 2, ENC["y0"], ENC["w"], ENC["d"], "h")
    V3.circle(xc, FAN_Y, HOLE / 2)
    V3.centre(xc, FAN_Y, HOLE / 2)
    for dx in (-1, 1):
        for dy in (-1, 1):
            S.screw(V3.X(xc + dx * FAN_PITCH / 2), V3.Y(FAN_Y + dy * FAN_PITCH / 2))
    for y in FIX_HOLES:
        V3.circle(xc, y, 2.75, "t")
    V3.circle(xc, C1_Y, 5, "t")
    V3.circle(C2[0] - T, C2[1], 5, "t")
    S.text(V3.X(C2[0] - T) + 1.6, V3.Y(C2[1]) + 3.4, "C2", 2.2)
    V3.line(xc, -8, xc, D_IN + 8, "c")
    V3.dim_h(0, W_IN, 0, 6)
    V3.dim_v(0, D_IN, 0, -6)
    S.text(V3.X(xc) - 1, V3.Y(60), "184.5 to", 2.1, "end")
    S.text(V3.X(xc) - 1, V3.Y(60) + 3, "centreline", 2.1, "end")
    tx = 306
    S.leader(V3.X(xc + 27), V3.Y(FAN_Y + 27), tx, 34, "Ø76 fan hole, centre 60 from the rear edge")
    S.leader(V3.X(xc + FAN_PITCH / 2), V3.Y(FAN_Y - FAN_PITCH / 2), tx, 42, "4 fan-screw pilots Ø2.5, 71.5 square")
    S.leader(V3.X(xc), V3.Y(C1_Y), tx, 50, "C1: Ø10 cable hole, 275 from the front")
    S.leader(V3.X(xc), V3.Y(FIX_HOLES[1]), tx, 58, "2 load-cell bolt holes, 230 and 245 from front")
    S.text(tx + 0.8, 62.2, "(Ø4.5 for M4 or Ø5.5 for M5: check the cell)", 2.3)
    S.leader(V3.X(xc + 70), V3.Y(ENC["y0"] + 60), tx, 72, "electronics box footprint 197 x 112,")
    S.text(tx + 0.8, 76.2, "10 from the front edge", 2.3)
    S.text(tx + 0.8, 86, "C2: Ø10 cable hole, 30 from the left", 2.5)
    S.text(tx + 0.8, 90, "and rear edges (heater wires)", 2.5)

    # ---------------- P5 back (inside face)
    V5 = View(S, 140, 252, k6)
    S.text(140, 148, "P5 - BACK, inside face", 2.8, bold=True)
    V5.rect(0, 0, PW, H)
    hx0, hz0 = XC - HTR_W / 2, T + HTR_Z0
    V5.rect(hx0, hz0, HTR_W, HTR_H, "h")
    for bx in (hx0 + 10, hx0 + HTR_W - 40):
        for bz in (hz0 + 10, hz0 + HTR_H - 40):
            V5.rect(bx, bz, 30, 30, "t", WOOD)
    for zs in (60, 180, 300, 420, 540):
        S.screw(V5.X(9), V5.Y(zs))
        S.screw(V5.X(PW - 9), V5.Y(zs))
    for xs in (100, XC, PW - 100):
        S.screw(V5.X(xs), V5.Y(9))
        S.screw(V5.X(xs), V5.Y(H - 9))
    V5.dim_v(0, hz0, 0, -6)
    V5.dim_v(0, H, 0, -12)
    V5.dim_h(0, PW, 0, 6)
    S.text(V5.X(XC), V5.Y(hz0 + HTR_H / 2) + 0.8, "heater tray", 2.2, "middle")
    S.text(V5.X(XC), V5.Y(460), "16 x 8G x 40 screws,", 2.2, "middle")
    S.text(V5.X(XC), V5.Y(460) + 3.3, "9 from the edge", 2.2, "middle")
    S.notes(140, 266, ["Tray on four 30 x 30 x 18 pine blocks.", "Bottom edge 98 from the panel bottom",
                       "(80 above the floor). Mark the block", "positions from your own tray."], 2.2, 3.4)

    # ---------------- P6 door (outside face)
    V6 = View(S, 238, 252, k6)
    S.text(238, 148, "P6 - DOOR, outside face", 2.8, bold=True)
    V6.rect(0, 0, PW, H)
    zw = H - WIN_Z
    V6.circle(XC, zw, WIN_D / 2)
    V6.centre(XC, zw, WIN_D / 2)
    V6.rect(XC - ACR / 2, zw - ACR / 2, ACR, ACR, "h")
    S.rect(V6.X(0) - 1.2, V6.Y(H), 1.2, H * k6, "t", ALU)
    for z in LATCH_Z:
        V6.rect(PW - 2, z - 15, 8, 30, "t", ALU)
    V6.dim_v(zw, H, 0, -6)
    V6.dim_v(0, H, 0, -12)
    V6.dim_h(0, PW, 0, 6)
    S.text(V6.X(14), V6.Y(130), "HINGE EDGE", 2.2, rot=-90)
    S.text(V6.X(XC), V6.Y(zw - 88), "Ø102 window (optional),", 2.2, "middle")
    S.text(V6.X(XC), V6.Y(zw - 88) + 3.3, "202.5 from either edge", 2.2, "middle")
    S.text(V6.X(PW - 12), V6.Y(175), "latch keepers at", 2.2, "end")
    S.text(V6.X(PW - 12), V6.Y(175) + 3.3, "150 and 450", 2.2, "end")
    S.notes(238, 266, ["Acrylic 150 x 150 x 3 on the", "outside, on a ring of foam seal,",
                       "4 screws. Door-switch magnet", "on the top edge."], 2.2, 3.4)

    # ---------------- P7 hook board (underside, front at the bottom) 1:4
    V7 = View(S, 327, 222, 0.25)
    S.text(322, 148, "P7 - HOOK BOARD, underside 1:4", 2.8, bold=True)
    S.text(322, 152.2, "(front edge at the bottom)", 2.2)
    V7.rect(0, 0, BOARD_W, BOARD_D)
    hx = [BOARD_W / 2 + c for c in COLS]
    hy = [BOARD_D / 2 + r for r in ROWS]
    for x in hx:
        for y in hy:
            V7.circle(x, y, 2.4, "o")
    for d in (-7.5, 7.5):
        V7.circle(BOARD_W / 2, BOARD_D / 2 + d, 2.75, "t", "#888")
    xs = [0] + hx + [BOARD_W]
    for a, b in zip(xs, xs[1:]):
        V7.dim_h(a, b, 0, 6)
    V7.dim_h(0, BOARD_W, 0, 12)
    ys = [0] + hy + [BOARD_D]
    for a, b in zip(ys, ys[1:]):
        V7.dim_v(a, b, 0, -6)
    S.notes(322, 242, ["12 hook pilots Ø3, 15 deep, from this face.", "2 bolt holes at the centre, 15 apart",
                       "front-to-back (Ø4.5 M4 or Ø5.5 M5).", "Overall 330 x 240."], 2.2, 3.4)
    return S


# ================================================================== sheet 3: details
def sheet3():
    S = Sheet(3, "DETAILS", "as noted")
    # ---------------- A: load cell and rack, 1:2
    VA = View(S, 18, 344, 0.5)
    S.text(18, 22, "A - LOAD CELL AND RACK, section on the centreline (front at left) 1:2", 3, bold=True)
    for r in ROWS:
        VA.rect(YC + r + 10 - 12.5, 440, 25, Z_HOOK + 22 - 440, "t", MEAT)
    VA.rect(0, H - T, FAN_Y - HOLE / 2, T, fill=WOOD)
    VA.rect(C1_Y - 5, H - T, 10, T, "t", "#fff")
    VA.rect(CELL_Y0, Z_CELL_BOT, CELL_L, CELL_T, fill=ALU)
    for y in FIX_HOLES:
        VA.rect(y - 4, Z_CELL_TOP, 8, SP_FIX, "t", "#888")
        VA.line(y, H + 4, y, Z_CELL_BOT + 3, "t")
        VA.rect(y - 4, H, 8, 3.5, "t", "#888")
    VA.rect(YC - BOARD_D / 2, Z_BOARD_BOT, BOARD_D, T, fill=WOOD)
    for y in FREE_HOLES:
        VA.rect(y - 4, Z_BOARD_TOP, 8, SP_FREE, "t", "#888")
        VA.line(y, Z_CELL_TOP - 3, y, Z_BOARD_BOT - 4, "t")
        VA.rect(y - 4, Z_BOARD_BOT - 3.5, 8, 3.5, "t", "#888")
    for r in ROWS:
        y = YC + r
        VA.line(y, Z_BOARD_BOT + 15, y, Z_HOOK + 10, "o")
        S.add(f'<path class="o" d="M{VA.X(y):.2f} {VA.Y(Z_HOOK + 10):.2f} A5 5 0 0 0 {VA.X(y + 20):.2f} {VA.Y(Z_HOOK + 10):.2f}"/>')
        VA.line(y + 20, Z_HOOK + 10, y + 20, Z_HOOK + 22, "o")
    S.text(VA.X(70), VA.Y(H - 9) + 0.9, "roof P3", 2.3, "middle")
    S.text(VA.X(2), VA.Y(Z_ROOF) + 4.5, "carcass front", 2.2)
    ch = [0, FREE_HOLES[0], FREE_HOLES[1], FIX_HOLES[0], FIX_HOLES[1], C1_Y]
    for a, b in zip(ch, ch[1:]):
        VA.dim_h(a, b, H, -9)
    rr = [0, YC - BOARD_D / 2] + [YC + r for r in ROWS] + [YC + BOARD_D / 2]
    for a, b in zip(rr, rr[1:]):
        VA.dim_h(a, b, 440, 7)
    tx = 182
    S.leader(VA.X(C1_Y), VA.Y(H - 9), tx, 39, "C1: Ø10 cable hole")
    S.leader(VA.X(FIX_HOLES[1]), VA.Y(H + 2), tx, 46, "M4 x 30 or M5 x 35 bolts, washer under each head")
    S.leader(VA.X(FIX_HOLES[1] + 4), VA.Y(Z_CELL_TOP + 2), tx, 53, "one spacer nut on every bolt")
    S.leader(VA.X(CELL_Y0 + CELL_L), VA.Y(Z_CELL_BOT + 6), tx, 60, "load cell: FIXED (cable) end to the roof,")
    S.text(tx + 0.8, 64.3, "FREE end to the hook board, arrow pointing down", 2.5)
    S.leader(VA.X(YC + BOARD_D / 2), VA.Y(Z_BOARD_BOT + 9), tx, 72, "hook board P7, 330 x 240 x 18")
    S.leader(VA.X(YC + 90), VA.Y(Z_HOOK + 40), tx, 82, "316 stainless hook in a Ø3 pilot, 15 deep")
    S.leader(VA.X(YC + 90 + 22), VA.Y(455), tx, 96, "nothing else may touch the board,")
    S.text(tx + 0.8, 100.3, "hooks or meat: it is the weighed part", 2.5)

    # ---------------- B: hinge side, plan 1:1
    S.text(262, 22, "B - HINGE SIDE, plan 1:1", 3, bold=True)
    S.rect(275, 38, 18, 40, "o", WOOD)
    S.rect(275, 81, 55, 18, "o", WOOD)
    S.rect(279, 78, 10, 3, "t", SEALC)
    S.rect(274, 66, 1, 13.5, "t", ALU)
    S.rect(274, 79.5, 1, 13.5, "t", ALU)
    S.circle(272.5, 79.5, 2.5, "t", ALU)
    S.line(275, 72, 286, 72, "t")
    S.line(275, 87, 286, 87, "t")
    S.text(284, 55, "P1", 2.4, "middle")
    S.text(312, 91.5, "P6 door", 2.4, "middle")
    S.leader(286, 79.5, 300, 70, "seal")
    S.leader(271.5, 77.5, 267, 67, "hinge", anchor="end")
    S.dim_h(275, 293, 38, 32, "18")
    S.dim_v(81, 99, 330, 336, "18")
    S.notes(262, 108, ["Seal: self-adhesive EPDM D-seal, 9 wide x 5.5",
                       "thick, one loop on the carcass front edges.",
                       "It compresses to 3. Hinge: laid flat across the",
                       "seam, pin over the gap. Fit it with the door held",
                       "on 3 mm shims so this side is pre-compressed."])

    # ---------------- C: latch side, plan 1:1
    S.text(348, 22, "C - LATCH SIDE, plan 1:1", 3, bold=True)
    S.rect(380, 38, 18, 40, "o", WOOD)
    S.rect(348, 81, 50, 18, "o", WOOD)
    S.rect(384, 78, 10, 3, "t", SEALC)
    S.rect(398, 46, 3, 28, "t", ALU)
    S.rect(401, 60, 2, 28, "t", ALU)
    S.rect(398, 84.5, 3.5, 9, "t", ALU)
    S.text(389, 55, "P2", 2.4, "middle")
    S.text(368, 91.5, "P6 door", 2.4, "middle")
    S.leader(387, 79.5, 372, 70, "seal", anchor="end")
    S.leader(402, 50, 404, 36, "latch", anchor="end")
    S.notes(348, 108, ["Toggle latch: body on the side face,",
                       "keeper on the door edge. Set it so it",
                       "snaps shut firmly against the seal.",
                       "Two latches: 150 and 450 from the",
                       "bottom."])

    # ---------------- D: intake vent, 1:2
    S.text(18, 140, "D - INTAKE VENT 1:2", 3, bold=True)
    S.text(20, 150, "OUTSIDE", 2.2)
    S.text(53, 150, "INSIDE", 2.2)
    S.rect(40, 152, 9, 21, "o", WOOD)
    S.rect(40, 211, 9, 21, "o", WOOD)
    S.rect(38.9, 166, 0.6, 52, "t", "#555")
    S.rect(36.4, 170, 2, 44, "t", ALU)
    for y in (192 - 17.9, 192 + 17.9):
        S.line(35.5, y, 46, y, "t")
    S.line(18, 192, 33, 192, "sig")
    S.arrow(33, 192, 0, "#1565C0")
    S.text(18, 190.4, "air in", 2.2)
    S.leader(39.2, 181, 31, 163, "mesh", anchor="end")
    S.leader(37.4, 206, 31, 222, "guard", anchor="end")
    S.dim_v(173, 211, 49, 56, "Ø76")
    S.dim_h(40, 49, 232, 238, "18")
    S.notes(18, 246, ["Ø76 hole in each side. Fly screen on the", "outside, clamped by an 80 mm fan guard",
                      "on 4 screws (71.5 square)."])

    # ---------------- E: exhaust and fan, 1:2
    S.text(108, 140, "E - EXHAUST AND FAN 1:2", 3, bold=True)
    S.rect(115, 196, 21, 9, "o", WOOD)
    S.rect(174, 196, 21, 9, "o", WOOD)
    S.rect(133, 195.4, 44, 0.6, "t", "#555")
    S.rect(135, 182.9, 40, 12.5, "o", PLAS)
    for x in (155 - 17.9, 155 + 17.9):
        S.line(x, 181.5, x, 203, "t")
    S.text(155, 190, "fan 80 x 80 x 25", 2.2, "middle")
    S.line(155, 180, 155, 164, "sig")
    S.arrow(155, 164, -90, "#1565C0")
    S.text(157, 171, "air out", 2.2)
    S.text(125.5, 201.4, "P3", 2.2, "middle")
    S.leader(177, 195.7, 186, 187, "mesh")
    S.dim_h(136, 174, 205, 212, "Ø76")
    S.text(155, 222, "inside the box", 2.2, "middle")
    S.notes(108, 246, ["Fan on top of the roof, blowing up and out.", "Fly screen clamped under the fan.",
                       "4 x 6G x 40 screws into Ø2.5 pilots."])

    # ---------------- F: window, 1:2
    S.text(212, 140, "F - WINDOW 1:2", 3, bold=True)
    S.text(214, 150, "OUTSIDE", 2.2)
    S.text(253, 150, "INSIDE", 2.2)
    S.rect(240, 152, 9, 15, "o", WOOD)
    S.rect(240, 217, 9, 15, "o", WOOD)
    S.rect(237.2, 154.5, 1.5, 75, "t", ACRYL)
    S.rect(238.7, 160, 1.3, 5, "t", SEALC)
    S.rect(238.7, 219, 1.3, 5, "t", SEALC)
    for y in (157.5, 226.5):
        S.line(236.2, y, 246, y, "t")
    S.leader(237.2, 186, 229, 174, "acrylic", anchor="end")
    S.leader(239.3, 221.5, 229, 213, "seal ring", anchor="end")
    S.dim_v(166.5, 217.5, 249, 256, "Ø102")
    S.notes(212, 246, ["Ø102 hole (102 mm saw from the kit).", "Acrylic 150 x 150 x 3 outside, on a",
                       "ring of foam seal, 4 screws + washers.", "Drill the acrylic slowly, Ø4.5."])

    # ---------------- G: heater tray mount, 1:4
    S.text(300, 140, "G - HEATER TRAY MOUNT 1:4", 3, bold=True)
    gz = lambda z: 228 - (z - T) * 0.25
    zt = T + HTR_Z0
    S.rect(380, gz(340), 4.5, gz(0) - gz(340), "o", WOOD)
    S.rect(326, 228, 54, 4.5, "o", WOOD)
    S.rect(343.75, gz(340), 6.25, gz(Z_STRIP_BOT) - gz(340), "t", MEAT)
    S.rect(326, gz(T + TRAY_H), 31, TRAY_H * 0.25, "t", ALU)
    for z in (zt + 5, zt + HTR_H - 35):
        S.rect(375.5, gz(z + 30), 4.5, 7.5, "t", WOOD)
    S.rect(370.5, gz(zt + HTR_H), 5, HTR_H * 0.25, "o", ALU)
    S.rect(373.6, gz(zt + 165), 1, 25, "t", PAD)
    for z in (zt + 20, zt + HTR_H - 20):
        S.line(369.5, gz(z), 383, gz(z), "t")
    S.dim_v(gz(zt), 228, 370.5, 363, "80")
    S.text(341.5, 222.3, "drip tray", 2.1, "middle")
    S.leader(343.75, 176, 336, 168, "strip", anchor="end")
    S.leader(374, gz(zt + 150), 391, 170, "pads")
    S.leader(372, gz(zt + 100), 391, 192, "tray")
    S.leader(377.7, gz(zt + 20), 391, 216, "block 18")
    S.notes(300, 240, ["Tray: open side to the wall, pads stuck inside it. Four 30 x 30 x 18 pine blocks.",
                       "One 8G x 40 screw through tray and block at each corner.",
                       "The back row of strips stays 80 mm clear of the tray."])
    return S


# ================================================================== sheet 4: electronics layout and wires
def sheet4(W):
    S = Sheet(4, "ELECTRONICS LAYOUT AND WIRE LENGTHS", "1:3, 1:5, 1:1.5")
    # ---------------- roof plan 1:3
    R = View(S, 18, 172, 1 / 3)
    S.text(18, 22, "ROOF PLAN 1:3 (front at the bottom)", 3, bold=True)
    R.rect(0, 0, PW, D_IN, "o")
    R.rect(0, D_IN, PW, T, "t", WOOD)
    R.rect(0, -SEAL - T, PW, T, "t", WOOD)
    R.rect(EX0, ENC["y0"], ENC["w"], ENC["d"], "o", PLAS)
    S.text(R.X(XC), R.Y(ENC["y0"] + 45), "ELECTRONICS BOX", 2.4, "middle")
    R.rect(XC - 40, FAN_Y - 40, 80, 80, "o", PLAS)
    R.circle(XC, FAN_Y, 38, "t", "#fff")
    S.text(R.X(XC), R.Y(FAN_Y) + 0.9, "M1 fan", 2.3, "middle")
    for y in FIX_HOLES:
        R.circle(XC, y, 4, "t", "#888")
    R.rect(XC - 9, 284, 18, 14, "h")
    R.circle(XC, C1_Y, 5, "t", "#fff")
    R.circle(C2[0], C2[1], 5, "t", "#fff")
    R.rect(PW - 75, 8, 30, 14, "t", "#7CB37C")
    R.rect(PW - 70, -SEAL - 14, 14, 8, "t", "#888")
    gy = ENC["y0"] + ENC["d"]
    GL = {"G1": (XC + 75, gy), "G2": (XC - 75, gy), "G3": (XC, gy), "G4": (XC + 38, gy), "G5": (EX0 + ENC["w"], 66)}

    def run(pts, cls):
        S.polyline([(R.X(x), R.Y(y)) for x, y in pts], cls)

    run([(XC - 77, gy), (XC - 77, gy + 30), (46, gy + 30), (46, C2[1])], "p12")
    run([(XC - 73, gy), (XC - 73, gy + 26), (50, gy + 26), (50, C2[1])], "gnd")
    run([(XC - 2, C1_Y), (XC - 2, gy)], "lc")
    run([(XC + 2, 291), (XC + 2, gy)], "i2c")
    run([(XC + 38, FAN_Y - 40), (XC + 38, gy)], "sig")
    run([(PW - 60, 22), (PW - 60, 66), (EX0 + ENC["w"], 66)], "sig")
    run([(XC + 75, gy), (XC + 75, D_IN + T + 25)], "p12")
    R.rect(XC + 69, 175, 12, 20, "t", "#F2C200")
    for gx, gyy in GL.values():
        R.circle(gx, gyy, 5, "t", "#fff")
    for kk in ("G1", "G2", "G3", "G4"):
        S.text(R.X(GL[kk][0]), R.Y(gy) + 4.4, kk, 2.1, "middle")
    S.text(R.X(GL["G5"][0]) - 2.6, R.Y(66) + 0.8, "G5", 2.1, "end")
    S.text(R.X(46) - 1.5, R.Y(260), "W8/W9", 2.1, "end")
    S.text(R.X(C2[0]) + 2.8, R.Y(C2[1]) + 0.8, "C2", 2.1)
    S.text(R.X(XC) + 3.2, R.Y(C1_Y) - 1.0, "C1", 2.1)
    S.text(R.X(XC - 12), R.Y(291) + 0.8, "U5 under roof", 2.1, "end")
    S.text(R.X(XC - 2) - 1.5, R.Y(200), "LC1 lead", 2.1, "end")
    S.text(R.X(XC) - 3, R.Y(237.5) + 0.8, "LC1 bolts", 2.1, "end")
    S.text(R.X(XC + 2) + 1.5, R.Y(180), "W18-21", 2.1)
    S.text(R.X(XC + 38) + 1.5, R.Y(215), "M1 lead", 2.1)
    S.text(R.X(XC + 75) + 3.5, R.Y(300), "PS1 lead", 2.1)
    S.text(R.X(XC + 81) + 1.5, R.Y(183), "J1 XT30", 2.1)
    S.text(R.X(PW - 45) + 1.2, R.Y(13), "S1", 2.1)
    S.text(R.X(PW - 60) + 1.5, R.Y(48), "W26-28", 2.1)
    S.text(R.X(PW - 63), R.Y(-SEAL - T) + 4.6, "magnet on door top", 2.1, "middle")
    S.text(R.X(120), R.Y(-SEAL - T / 2) + 0.8, "door P6", 2.1, "middle")
    S.text(R.X(120), R.Y(D_IN + T / 2) + 0.8, "back P5", 2.1, "middle")

    # ---------------- enclosure layout 1:1.5
    S.text(18, 190, "ELECTRONICS BOX LAYOUT 1:1.5 (lid off, front at the bottom)", 3, bold=True)
    Ev = View(S, 18, 277, 2 / 3)
    Ev.rect(0, 0, ENC["w"], ENC["d"], "o", "#F4F4F2")
    mods = [(62, 38, 60, 26, "U1 ESP32"), (8, 38, 46, 24, "U2 buck"), (8, 78, 36, 20, "U3 MOSFET"), (82, 78, 34, 20, "U4 HX710"),
            (150, 80, 32, 20, "X1 +12V"), (150, 52, 32, 20, "X2 GND"), (150, 26, 38, 12, "F1 10 A")]
    for x, y, w, h, lab in mods:
        Ev.rect(x, y, w, h, "t", "#fff")
        S.text(Ev.X(x + w / 2), Ev.Y(y + h / 2) + 0.8, lab, 2.2, "middle")
    for lab, gx in (("G2", 23.5), ("G3", 98.5), ("G4", 136.5), ("G1", 173.5)):
        Ev.circle(gx, ENC["d"], 6, "t", "#fff")
        S.text(Ev.X(gx), Ev.Y(ENC["d"]) - 5.2, lab, 2.1, "middle")
    Ev.circle(ENC["w"], 56, 6, "t", "#fff")
    S.text(Ev.X(ENC["w"]) + 5, Ev.Y(56) + 0.8, "G5", 2.1)
    Ev.rect(20, -3, 27, 6, "t", "#222")
    S.text(Ev.X(33.5), Ev.Y(0) + 6.4, "U6 OLED", 2.1, "middle")
    for i in range(6):
        Ev.circle(65 + 15 * i, 0, 2.6, "t", "#fff")
    S.text(Ev.X(102.5), Ev.Y(0) + 6.4, "D1 ... D6", 2.1, "middle")
    Ev.circle(170, 0, 6, "t", "#fff")
    S.text(Ev.X(170), Ev.Y(0) + 7.6, "SW1", 2.1, "middle")

    # ---------------- inside elevation 1:5
    S.text(168, 22, "INSIDE, LOOKING AT THE BACK WALL 1:5", 3, bold=True)
    B = View(S, 168, 154, 0.2)
    B.rect(0, 0, T, H, "t", WOOD)
    B.rect(PW - T, 0, T, H, "t", WOOD)
    B.rect(T, H - T, W_IN, T, "t", WOOD)
    B.rect(T, 0, W_IN, T, "t", WOOD)
    hx0, hz0 = XC - HTR_W / 2, T + HTR_Z0
    zj = hz0 + HTR_H / 2
    B.rect(hx0, hz0, HTR_W, HTR_H, "o", ALU)
    for dx in (-80, 80):
        B.rect(XC + dx - 50, zj - 50, 100, 100, "h", "#F6C9B0")
    S.polyline([(B.X(C2[0] - 3), B.Y(H - T)), (B.X(C2[0] - 3), B.Y(zj + 6)), (B.X(XC + 80), B.Y(zj + 6))], "p12")
    S.polyline([(B.X(C2[0] + 3), B.Y(H - T)), (B.X(C2[0] + 3), B.Y(zj - 6)), (B.X(XC + 80), B.Y(zj - 6))], "gnd")
    B.rect(XC - 9, H - T - 9, 18, 6, "t", "#7CB37C")
    S.text(B.X(XC + 9) + 1, B.Y(H - T - 8), "U5 SHT41", 2.1)
    S.text(B.X(C2[0]), B.Y(H) - 1.2, "C2", 2.1, "middle")
    S.text(B.X(XC), B.Y(H) - 1.2, "C1", 2.1, "middle")
    S.text(B.X(C2[0] + 3) + 1.5, B.Y(430), "W8/W9", 2.1)
    S.text(B.X(XC - 80), B.Y(zj + 28), "HTR1", 2.1, "middle")
    S.text(B.X(XC + 80), B.Y(zj + 28), "HTR2", 2.1, "middle")
    S.text(B.X(XC), B.Y(hz0) + 3.6, "heater tray (pads on the wall side)", 2.1, "middle")
    S.notes(168, 163, ["W8/W9: through C2, down the rear-left corner",
                       "(clip every 150 mm), then across to the pads.",
                       "Join both pads' leads to W8/W9 at the tray:",
                       "solder + heat-shrink. Pads are in parallel,",
                       "no polarity.",
                       "U5: under the roof, between C1 and the fan",
                       "hole. Its wires go up through C1."])

    # ---------------- wire schedule
    x0, y0 = 256, 22
    S.text(x0, y0, "WIRE SCHEDULE - length = routed path + 15 %, rounded up to 50 mm", 2.8, bold=True)
    cols = (x0, x0 + 14, x0 + 90, x0 + 111, 409)
    rows = [("ID", "From → to", "Net", "Wire", "mm")] + W["rows"] + W["own"]
    y = y0 + 6
    for i, r in enumerate(rows):
        yy = y + i * 3.55
        b = i == 0
        S.text(cols[0], yy, r[0], 2.1, bold=b)
        S.text(cols[1], yy, r[1], 2.1, bold=b)
        S.text(cols[2], yy, r[2], 2.1, bold=b)
        S.text(cols[3], yy, r[3], 2.1, bold=b)
        S.text(cols[4], yy, r[4], 2.1, "end", bold=b)
    S.line(x0, y + 1.2, 409, y + 1.2, "t")
    yo = y + len(W["rows"]) * 3.55 + 1.2
    S.line(x0, yo, 409, yo, "t")
    yn = y + len(rows) * 3.55 + 4
    S.notes(x0, yn, [
        f"18 AWG needed: red {W['red']} mm, black {W['black']} mm. Bought: 2000 mm of each.",
        "Cable glands: G1 supply, G2 heater pair, G3 load cell + SHT41, G4 fan, G5 door switch.",
        "R7 10 kΩ: U3 Signal+ to GND. R8 10 kΩ: IO35 to 3V3. R1-R6 330 Ω in series with D1-D6.",
        "If the load cell's own lead is shorter than the reach shown, extend all four cores",
        "(solder + heat-shrink). Jumper lengths inside the box are nominal: 100-200 mm all work.",
        "Net names and part numbers match design/SCHEMATIC.svg.",
        "Unplug J1 (12 V) before connecting USB to U1.",
    ], 2.3, 3.9)
    return S


# ================================================================== 3D render page (three.js)
RENDER = r"""<!doctype html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>Smart biltong box - render</title>
<style>
html,body{margin:0;height:100%;overflow:hidden;background:linear-gradient(#f3f1ec,#dcd8cf);font-family:Arial,Helvetica,sans-serif}
#ui{position:absolute;top:12px;left:12px;display:flex;gap:8px;flex-wrap:wrap}
#ui button{padding:8px 14px;border:1px solid #888;border-radius:6px;background:#fff;font-size:14px;cursor:pointer}
#ui button.on{background:#333;color:#fff}
#hint{position:absolute;bottom:10px;left:12px;color:#555;font-size:12px}
canvas{display:block}
</style></head><body>
<div id="ui"><button id="bDoor">Door</button><button id="bExp">Exploded</button><button id="bMeat" class="on">Meat</button></div>
<div id="hint">Drag to orbit, scroll to zoom, right-drag to pan</div>
<script src="https://cdnjs.cloudflare.com/ajax/libs/three.js/r128/three.min.js"></script>
<script src="https://cdn.jsdelivr.net/npm/three@0.128.0/examples/js/controls/OrbitControls.js"></script>
<script>
const P = __PARAMS__;
const scene = new THREE.Scene();
const cam = new THREE.PerspectiveCamera(32, innerWidth / innerHeight, 10, 9000);
const R = new THREE.WebGLRenderer({antialias: true, alpha: true});
R.setPixelRatio(Math.min(devicePixelRatio, 2)); R.setSize(innerWidth, innerHeight);
R.shadowMap.enabled = true; R.shadowMap.type = THREE.PCFSoftShadowMap; R.outputEncoding = THREE.sRGBEncoding;
document.body.appendChild(R.domElement);
const ctl = new THREE.OrbitControls(cam, R.domElement);
ctl.target.set(0, 330, 0); cam.position.set(860, 780, 1320); ctl.enableDamping = true; ctl.update();
scene.add(new THREE.HemisphereLight(0xffffff, 0xb5ac9c, 0.8));
const sun = new THREE.DirectionalLight(0xffffff, 0.8); sun.position.set(600, 1500, 1000); sun.castShadow = true;
sun.shadow.mapSize.set(2048, 2048);
Object.assign(sun.shadow.camera, {left: -1100, right: 1100, top: 1400, bottom: -500, near: 100, far: 4500});
sun.shadow.camera.updateProjectionMatrix(); scene.add(sun);
const fill = new THREE.DirectionalLight(0xffffff, 0.25); fill.position.set(-800, 500, 600); scene.add(fill);
const ground = new THREE.Mesh(new THREE.PlaneGeometry(9000, 9000), new THREE.ShadowMaterial({opacity: 0.2}));
ground.rotation.x = -Math.PI / 2; ground.position.y = -6; ground.receiveShadow = true; scene.add(ground);

// box coordinates: x across, y = depth from the carcass front, z = height
const V = (x, y, z) => new THREE.Vector3(x - P.PW / 2, z, P.D_IN / 2 - y);
function wood(vertical, rep) {
  const c = document.createElement('canvas'); c.width = c.height = 256; const g = c.getContext('2d');
  g.fillStyle = '#dcb983'; g.fillRect(0, 0, 256, 256);
  for (let i = 0; i < 90; i++) {
    g.strokeStyle = 'rgba(120,80,35,' + (0.05 + Math.random() * 0.12) + ')'; g.lineWidth = 0.5 + Math.random() * 1.5;
    const p = Math.random() * 256, j = () => p + 8 * Math.random() - 4; g.beginPath();
    if (vertical) { g.moveTo(p, 0); g.bezierCurveTo(j(), 85, j(), 170, j(), 256); }
    else { g.moveTo(0, p); g.bezierCurveTo(85, j(), 170, j(), 256, j()); }
    g.stroke();
  }
  const t = new THREE.CanvasTexture(c); t.encoding = THREE.sRGBEncoding;
  if (rep) { t.wrapS = t.wrapT = THREE.RepeatWrapping; t.repeat.set(rep, rep); }
  return new THREE.MeshStandardMaterial({map: t, roughness: 0.78});
}
const M = {
  woodV: wood(true), woodH: wood(false), woodXV: wood(true, 1 / 640), woodXH: wood(false, 1 / 640),
  metal: new THREE.MeshStandardMaterial({color: 0xcdd1d5, metalness: 0.35, roughness: 0.45}),
  foil: new THREE.MeshStandardMaterial({color: 0xe4e6e8, metalness: 0.3, roughness: 0.4, side: THREE.DoubleSide}),
  dark: new THREE.MeshStandardMaterial({color: 0x1e1f21, roughness: 0.55}),
  grey: new THREE.MeshStandardMaterial({color: 0x9b9c99, roughness: 0.6}),
  seal: new THREE.MeshStandardMaterial({color: 0x161616, roughness: 0.9}),
  pad: new THREE.MeshStandardMaterial({color: 0xd9541e, roughness: 0.7}),
  mesh: new THREE.MeshStandardMaterial({color: 0x2b2b2b, transparent: true, opacity: 0.55, side: THREE.DoubleSide}),
  acrylic: new THREE.MeshStandardMaterial({color: 0xd4ecf7, transparent: true, opacity: 0.25, roughness: 0.05}),
  pcb: new THREE.MeshStandardMaterial({color: 0x2e7d4f, roughness: 0.6}),
};
const parts = [];
function reg(obj, ex) { obj.userData.base = obj.position.clone(); obj.userData.ex = new THREE.Vector3(ex[0], ex[1], ex[2]); parts.push(obj); scene.add(obj); return obj; }
function bx(w, h, d, mat, pos) { const m = new THREE.Mesh(new THREE.BoxGeometry(w, h, d), mat); m.position.copy(pos); m.castShadow = m.receiveShadow = true; return m; }
function holed(w, h, t, holes, mat) {
  const s = new THREE.Shape(); s.moveTo(0, 0); s.lineTo(w, 0); s.lineTo(w, h); s.lineTo(0, h); s.lineTo(0, 0);
  for (const o of holes) { const p = new THREE.Path(); p.absarc(o.x, o.y, o.r, 0, Math.PI * 2, true); s.holes.push(p); }
  const m = new THREE.Mesh(new THREE.ExtrudeGeometry(s, {depth: t, bevelEnabled: false, curveSegments: 48}), mat);
  m.castShadow = m.receiveShadow = true; return m;
}

// ---- sides with intake holes, screens and guards
const sides = {};
for (const sgn of [-1, 1]) {
  const g = new THREE.Group();
  const m = holed(P.D_IN, P.H, P.T, [{x: P.INTAKE_Y, y: P.INTAKE_Z, r: P.HOLE / 2}], M.woodXV);
  m.rotation.y = Math.PI / 2; m.position.set(sgn < 0 ? -P.PW / 2 : P.PW / 2 - P.T, 0, P.D_IN / 2); g.add(m);
  const c0 = V(P.PW / 2, P.INTAKE_Y, P.INTAKE_Z);
  const disc = new THREE.Mesh(new THREE.CircleGeometry(46, 40), M.mesh); disc.rotation.y = Math.PI / 2;
  disc.position.set(sgn * (P.PW / 2 + 1), c0.y, c0.z); g.add(disc);
  for (const r of [38, 24, 10]) { const ring = new THREE.Mesh(new THREE.TorusGeometry(r, 1.4, 8, 48), M.metal); ring.rotation.y = Math.PI / 2; ring.position.set(sgn * (P.PW / 2 + 3), c0.y, c0.z); g.add(ring); }
  sides[sgn] = reg(g, [sgn * 240, 0, 0]);
}
// hinge (left) and latch bodies (right)
const pin = new THREE.Mesh(new THREE.CylinderGeometry(3, 3, P.H - 10, 16), M.metal);
pin.position.set(-P.PW / 2 - 3, P.H / 2, P.D_IN / 2 + P.SEAL / 2); sides[-1].add(pin);
sides[-1].add(bx(1, P.H - 10, 13, M.metal, new THREE.Vector3(-P.PW / 2 - 0.6, P.H / 2, P.D_IN / 2 - 6.5)));
for (const z of P.LATCH_Z) {
  sides[1].add(bx(3, 16, 40, M.metal, new THREE.Vector3(P.PW / 2 + 1.5, z, P.D_IN / 2 - 26)));
  sides[1].add(bx(2.5, 10, 34, M.metal, new THREE.Vector3(P.PW / 2 + 4.3, z, P.D_IN / 2 - 6)));
}
// ---- roof (fan hole), floor, back
const roof = holed(P.W_IN, P.D_IN, P.T, [{x: P.W_IN / 2, y: P.FAN_Y, r: P.HOLE / 2}], M.woodXH);
roof.rotation.x = -Math.PI / 2; roof.position.set(-P.PW / 2 + P.T, P.H - P.T, P.D_IN / 2); reg(roof, [0, 200, 0]);
reg(bx(P.W_IN, P.T, P.D_IN, M.woodH, V(P.PW / 2, P.D_IN / 2, P.T / 2)), [0, -130, 0]);
reg(bx(P.PW, P.H, P.T, M.woodV, V(P.PW / 2, P.D_IN + P.T / 2, P.H / 2)), [0, 0, -320]);
// ---- fan
const fan = new THREE.Group();
const fr = holed(80, 80, 25, [{x: 40, y: 40, r: 38}], M.dark); fr.rotation.x = -Math.PI / 2; fr.position.set(-40, 0, 40); fan.add(fr);
const hub = new THREE.Mesh(new THREE.CylinderGeometry(15, 15, 14, 32), M.dark); hub.position.y = 12; fan.add(hub);
for (let i = 0; i < 7; i++) { const b = new THREE.Mesh(new THREE.BoxGeometry(24, 1.2, 13), M.dark); const a = i / 7 * Math.PI * 2; b.position.set(Math.cos(a) * 25, 12, Math.sin(a) * 25); b.rotation.set(0.5, -a, 0); fan.add(b); }
const fm = new THREE.Mesh(new THREE.CircleGeometry(40, 40), M.mesh); fm.rotation.x = -Math.PI / 2; fm.position.y = 0.3; fan.add(fm);
fan.position.copy(V(P.PW / 2, P.FAN_Y, P.H)); reg(fan, [0, 330, 0]);
// ---- electronics box with OLED, LEDs, button
const enc = new THREE.Group();
enc.add(bx(P.ENC.w, P.ENC.h, P.ENC.d, M.grey, new THREE.Vector3(0, P.ENC.h / 2, 0)));
enc.add(bx(P.ENC.w + 1, 2, P.ENC.d + 1, M.dark, new THREE.Vector3(0, P.ENC.h - 6, 0)));
const zf = P.ENC.d / 2 + 0.6, x0 = -P.ENC.w / 2;
const oc = document.createElement('canvas'); oc.width = 256; oc.height = 128; const og = oc.getContext('2d');
og.fillStyle = '#000'; og.fillRect(0, 0, 256, 128); og.fillStyle = '#7fe3ff'; og.font = 'bold 30px Arial'; og.fillText('DRYING 2', 10, 36);
og.font = '26px Arial'; og.fillText('25.6°C   48%', 10, 76); og.fillText('lost 31 / 52%', 10, 112);
const ot = new THREE.CanvasTexture(oc); ot.encoding = THREE.sRGBEncoding;
enc.add(bx(31, 18, 1, M.dark, new THREE.Vector3(x0 + 33.5, 38, zf)));
const oled = new THREE.Mesh(new THREE.PlaneGeometry(27, 14), new THREE.MeshBasicMaterial({map: ot})); oled.position.set(x0 + 33.5, 38, zf + 0.7); enc.add(oled);
[0x2ecc40, 0xffc400, 0xffc400, 0xffc400, 0x2f7bff, 0xff3b30].forEach((c, i) => {
  const l = new THREE.Mesh(new THREE.SphereGeometry(2.6, 16, 12), new THREE.MeshStandardMaterial({color: c, emissive: c, emissiveIntensity: i === 0 || i === 2 ? 0.9 : 0.12}));
  l.position.set(x0 + 65 + 15 * i, 22, zf); enc.add(l); });
const btn = new THREE.Mesh(new THREE.CylinderGeometry(8, 8, 6, 28), M.dark); btn.rotation.x = Math.PI / 2; btn.position.set(x0 + 170, 34, zf + 2); enc.add(btn);
enc.position.copy(V(P.PW / 2, P.ENC.y0 + P.ENC.d / 2, P.H)); reg(enc, [0, 430, 0]);
reg(bx(30, 5, 14, M.pcb, V(P.PW - 60, 15, P.H + 2.5)), [0, 200, 0]);
// ---- door seal
const seal = new THREE.Group(); const zs = P.D_IN / 2 + 1.7;
seal.add(bx(P.PW - 8, 10, 3.4, M.seal, new THREE.Vector3(0, P.H - 9, zs)));
seal.add(bx(P.PW - 8, 10, 3.4, M.seal, new THREE.Vector3(0, 9, zs)));
seal.add(bx(10, P.H - 8, 3.4, M.seal, new THREE.Vector3(-P.PW / 2 + 9, P.H / 2, zs)));
seal.add(bx(10, P.H - 8, 3.4, M.seal, new THREE.Vector3(P.PW / 2 - 9, P.H / 2, zs)));
reg(seal, [0, 0, 120]);
// ---- door (pivots on the hinge at its left edge)
const door = new THREE.Group(); const dz = P.SEAL / 2, wz = P.H - P.WIN_Z;
const dp = holed(P.PW, P.H, P.T, [{x: P.PW / 2, y: wz, r: P.WIN_D / 2}], M.woodXV); dp.position.set(0, 0, dz); door.add(dp);
door.add(bx(P.ACR, P.ACR, 3, M.acrylic, new THREE.Vector3(P.PW / 2, wz, dz + P.T + 1.6)));
for (const sx of [-1, 1]) for (const sy of [-1, 1]) { const s = new THREE.Mesh(new THREE.CylinderGeometry(3, 3, 2, 12), M.metal); s.rotation.x = Math.PI / 2; s.position.set(P.PW / 2 + sx * 65, wz + sy * 65, dz + P.T + 3.6); door.add(s); }
for (const z of P.LATCH_Z) door.add(bx(3, 14, 10, M.metal, new THREE.Vector3(P.PW + 1.5, z, dz + 9)));
door.add(bx(1, P.H - 10, 13, M.metal, new THREE.Vector3(-0.6, P.H / 2, dz + 6.5)));
door.add(bx(14, 6, 8, M.dark, new THREE.Vector3(P.PW - 63, P.H + 3, dz + 9)));
door.position.set(-P.PW / 2, 0, P.D_IN / 2 + P.SEAL / 2); reg(door, [0, 0, 320]);
// ---- rack: load cell, hook board, hooks, meat
const rack = new THREE.Group(), meat = new THREE.Group();
rack.add(bx(P.CELL_T, P.CELL_T, P.CELL_L, M.metal, V(P.PW / 2, P.CELL_Y0 + P.CELL_L / 2, P.Z_CELL_BOT + P.CELL_T / 2)));
rack.add(bx(P.BOARD_W, P.T, P.BOARD_D, M.woodH, V(P.PW / 2, P.YC, P.Z_BOARD_BOT + P.T / 2)));
const lens = [330, 280, 300, 250, 345, 270, 310, 260, 290, 320, 240, 350]; let k = 0;
for (const c of P.COLS) for (const r of P.ROWS) {
  const h = new THREE.Group();
  const sh = new THREE.Mesh(new THREE.CylinderGeometry(2.4, 2.4, 50, 10), M.metal); sh.position.set(-10, 25, 0); h.add(sh);
  const u = new THREE.Mesh(new THREE.TorusGeometry(10, 2.4, 8, 20, Math.PI), M.metal); u.rotation.z = Math.PI; h.add(u);
  h.rotation.y = Math.PI / 2; h.position.copy(V(P.PW / 2 + c, P.YC + r, P.Z_BOARD_BOT - 50)); rack.add(h);
  const L = lens[k++ % 12]; const col = new THREE.Color().setHSL(0.01 + 0.012 * (k % 3), 0.62, 0.17 + 0.02 * (k % 4));
  const s = bx(60, L, 24, new THREE.MeshStandardMaterial({color: col, roughness: 0.9}), V(P.PW / 2 + c, P.YC + r, P.Z_BOARD_BOT - 54 - L / 2));
  s.rotation.y = (k % 5 - 2) * 0.05; meat.add(s);
}
rack.add(meat); reg(rack, [0, 90, 0]);
// ---- heater tray on the back wall
const htr = new THREE.Group(); const hy = P.D_IN - P.HTR_SP - P.HTR_T, hzc = P.T + P.HTR_Z0 + P.HTR_H / 2;
htr.add(bx(P.HTR_W, P.HTR_H, 2, M.metal, V(P.PW / 2, hy + 1, hzc)));
for (const s of [-1, 1]) {
  htr.add(bx(P.HTR_W, 2, P.HTR_T, M.metal, V(P.PW / 2, hy + P.HTR_T / 2, hzc + s * (P.HTR_H / 2 - 1))));
  htr.add(bx(2, P.HTR_H, P.HTR_T, M.metal, V(P.PW / 2 + s * (P.HTR_W / 2 - 1), hy + P.HTR_T / 2, hzc)));
  htr.add(bx(100, 100, 2, M.pad, V(P.PW / 2 + s * 80, hy + 3.5, hzc)));
  for (const t of [-1, 1]) htr.add(bx(30, 30, P.HTR_SP, M.woodH, V(P.PW / 2 + s * (P.HTR_W / 2 - 25), P.D_IN - P.HTR_SP / 2, hzc + t * (P.HTR_H / 2 - 25))));
}
reg(htr, [0, 0, -160]);
// ---- foil drip tray
const tray = new THREE.Group();
tray.add(bx(P.TRAY_L, 1.5, P.TRAY_W, M.foil, V(P.PW / 2, P.YC, P.T + 1)));
for (const s of [-1, 1]) {
  tray.add(bx(P.TRAY_L, P.TRAY_H, 1.5, M.foil, V(P.PW / 2, P.YC + s * P.TRAY_W / 2, P.T + P.TRAY_H / 2)));
  tray.add(bx(1.5, P.TRAY_H, P.TRAY_W, M.foil, V(P.PW / 2 + s * P.TRAY_L / 2, P.YC, P.T + P.TRAY_H / 2)));
}
reg(tray, [0, -65, 0]);
for (const sx of [-1, 1]) for (const sz of [-1, 1]) { const f = new THREE.Mesh(new THREE.CylinderGeometry(13, 13, 6, 20), M.dark); f.position.set(sx * (P.PW / 2 - 35), -3, sz * (P.D_IN / 2 - 35)); scene.add(f); }

// ---- controls
let doorT = 0, doorK = 0, exT = 0, exK = 0;
const q = new URLSearchParams(location.hash.slice(1));
if (q.has('door')) doorT = doorK = 1;
if (q.has('exploded')) { exT = exK = 1; cam.position.set(1650, 1450, 2550); ctl.target.set(0, 420, 0); }
if (q.has('nomeat')) meat.visible = false;
if (q.has('noui')) { document.getElementById('ui').style.display = 'none'; document.getElementById('hint').style.display = 'none'; }
const $ = id => document.getElementById(id);
function sync() { $('bDoor').classList.toggle('on', doorT === 1); $('bExp').classList.toggle('on', exT === 1); $('bMeat').classList.toggle('on', meat.visible); }
$('bDoor').onclick = () => { doorT = 1 - doorT; sync(); };
$('bExp').onclick = () => { exT = 1 - exT; sync(); };
$('bMeat').onclick = () => { meat.visible = !meat.visible; sync(); };
sync();
function tick() {
  requestAnimationFrame(tick);
  doorK += (doorT - doorK) * 0.08; exK += (exT - exK) * 0.08;
  door.rotation.y = -doorK * 1.95;
  for (const p of parts) p.position.copy(p.userData.base).addScaledVector(p.userData.ex, exK);
  ctl.update(); R.render(scene, cam);
}
tick();
addEventListener('resize', () => { cam.aspect = innerWidth / innerHeight; cam.updateProjectionMatrix(); R.setSize(innerWidth, innerHeight); });
</script></body></html>
"""


def main():
    W = wires()
    report = checks(W)
    clashes = {}
    for fname, sheet in (("BOX-01_assembly.svg", sheet1()), ("BOX-02_parts_cutlist.svg", sheet2()),
                         ("BOX-03_details.svg", sheet3()), ("BOX-04_electronics_wiring.svg", sheet4(W))):
        clashes[fname] = sheet.save(fname)
    params = dict(PW=PW, T=T, H=H, W_IN=W_IN, D_IN=D_IN, SEAL=SEAL, HOLE=HOLE, FAN_Y=FAN_Y, INTAKE_Y=INTAKE_Y,
                  INTAKE_Z=INTAKE_Z, YC=YC, BOARD_W=BOARD_W, BOARD_D=BOARD_D, COLS=COLS, ROWS=ROWS, CELL_L=CELL_L,
                  CELL_T=CELL_T, CELL_Y0=CELL_Y0, Z_CELL_BOT=Z_CELL_BOT, Z_BOARD_BOT=Z_BOARD_BOT, TRAY_L=TRAY_L,
                  TRAY_W=TRAY_W, TRAY_H=TRAY_H, HTR_W=HTR_W, HTR_H=HTR_H, HTR_T=HTR_T, HTR_SP=HTR_SP, HTR_Z0=HTR_Z0,
                  WIN_D=WIN_D, WIN_Z=WIN_Z, ACR=ACR, LATCH_Z=LATCH_Z, ENC=ENC)
    with open(os.path.join(HERE, "render.html"), "w", encoding="utf-8") as f:
        f.write(RENDER.replace("__PARAMS__", json.dumps(params)))
    for fname, cl in clashes.items():
        report.append(f"{'OK  ' if not cl else 'WARN'} {fname}: {len(cl)} overlapping text pairs")
        for a, b in cl[:12]:
            report.append(f"       '{a}'  <->  '{b}'")
    text = "\n".join(report)
    with open(os.path.join(HERE, "box_checks.txt"), "w", encoding="utf-8") as f:
        f.write(text + "\n")
    print(text.encode("ascii", "replace").decode())


if __name__ == "__main__":
    main()
