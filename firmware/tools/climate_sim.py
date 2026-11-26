"""climate_sim.py - a whole batch on the PC: the box, the meat, the room, and the controllers.

Why: batch 1 showed the heater and the fan fighting each other, and the box
can't be tested from here. So the controllers are tried on a model of the box
first, in rooms from cold-and-dry to hot-and-humid, with the fan's real airflow
unknown (weak or strong), and compared on what matters: humidity in the band,
temperature, how fast the meat dries, and the energy used.

    python tools/climate_sim.py              all the scenarios, the summary table
    python tools/climate_sim.py --plot --only 0,2,9 --out ../docs/images/controller_sim.png
                                             ...and a chart of the batch-1 room for those controllers
    python tools/climate_sim.py --check ../test_logs/batch_0005.csv     the meat model against batch 1
    python tools/climate_sim.py --batch1 ../test_logs/batch_0005.csv --plot --out ../docs/images/batch1_replay.png
                                             batch 1's own weather, rebuilt from its log, through
                                             v1.0 (does the model match what happened?) and v1.2

THE MODEL (physical units, one step = 10 s)
  Heat:   the pads lag the heater % (90 s); the air is small and fast; the heavy
          parts (tub walls, rack, meat) are big and slow. Heat leaves through the
          walls (G_WALL W/K) and with the air the fan pushes through (0.335 W/K
          per m3/h). Evaporation cools: 0.68 W per g/h of water.
          Calibrated: 100 % heat lifts the box ~4.5 C at fan 20 % (quick test,
          2026-11-20); the slow part takes ~45 min; the fan changed batch 1's heat
          loss very little between 40 and 50 %.
  Water:  the box air's water (g/m3) = room air + what the meat gives off, carried
          out by the airflow Q(fan). The tub walls and meat surfaces soak some up
          and give it back (an effective volume V_EFF), so it changes slowly.
  Drips:  the marinade dripping off in the first hours lands in a puddle on the
          tub floor and evaporates back into the air (K_PUDDLE) - unless there's a
          drain hole (Variant.drain). Batch 1's first hours: the meat's loss fell
          from 27 to 8 g/h while the air's water stayed ~17 g/m3.
  Meat:   two limits, the smaller wins: early the surface (rate ~ vapour-pressure
          deficit), later the inside (rate = (W - floor) / tau). The floor rises with
          humidity; tau shortens ~3.5 % per degree warmer. Calibrated on batch 1
          (--check): fed batch 1's real air, it reproduces its weight to 4.5 g rms.
  Fan:    how much air it really moves is unknown - so every room is run twice,
          WEAK (4 -> 14 m3/h, screened holes) and STRONG (10 -> 60 m3/h).

THE CONTROLLERS - each a copy of a firmware version's logic (VARIANTS lists them all)
  v1.0   batch 1: fan ceilings 60/50/40 %, 2 % steps; heater time limits.
  v1.1   no fan ceilings, steps that double while the humidity climbs; heater time limits.
  v1.2   no heater time limits; the fan and a warm/cool shift of the aim decided
         together, heat first when the heater is flat out (Brain12 = decideFan()
         in src/climate_control.cpp, line for line). The other variants are the
         ideas tried on the way there, kept so the comparison can be re-run.
"""

import argparse
import math
from dataclasses import dataclass, field

import numpy as np

DT = 10.0                       # seconds per step
H = 3600.0

# ---------------------------------------------------------------- physics


def esat_kpa(t):
    """Saturation vapour pressure of water over a flat surface, kPa (Tetens)."""
    return 0.6108 * math.exp(17.27 * t / (t + 237.3))


def ah_from_rh(t, rh):
    """Absolute humidity, g of water per m3 of air."""
    return 2167.0 * esat_kpa(t) * rh / 100.0 / (273.15 + t)


def rh_from_ah(t, ah):
    return min(100.0, ah * (273.15 + t) / (2167.0 * esat_kpa(t)) * 100.0)


@dataclass
class Room:
    name: str
    t_mean: float
    t_swing: float      # +- over the day
    ah_mean: float      # g/m3
    ah_swing: float

    def at(self, s):
        ph = 2 * math.pi * (s / H) / 24.0
        return self.t_mean + self.t_swing * math.sin(ph), self.ah_mean + self.ah_swing * math.sin(ph + 0.7)


ROOMS = [
    Room("batch-1 humid", 22.5, 1.5, 14.0, 1.5),     # ~70 % RH at 22.5 C - what batch 1 saw
    Room("cold dry",      16.0, 2.0,  7.0, 1.0),     # winter: ~50 % RH at 16 C
    Room("hot humid",     28.0, 2.5, 18.0, 1.5),     # summer: ~65 % RH at 28 C
    Room("mild dry",      22.0, 2.0,  9.0, 1.0),     # ~46 % RH at 22 C
    Room("cool humid",    18.0, 1.5, 12.0, 1.0),     # ~78 % RH at 18 C: Drying 1 can't reach 23 C
]


@dataclass
class Fan:
    name: str
    q20: float           # m3/h at 20 %
    q100: float          # m3/h at 100 %

    def q(self, pct):
        pct = max(pct, 0.0)
        if pct < 20:
            return self.q20 * pct / 20.0 + 0.5        # natural leakage when it's slow/off
        return self.q20 + (self.q100 - self.q20) * (pct - 20) / 80.0


FANS = [Fan("weak", 4.0, 14.0), Fan("strong", 10.0, 60.0)]

G_WALL = 13.0         # W/K: heat through the tub walls (air -> room, via the heavy parts)
HEATER_W = 60.0
LATENT_W_PER_GH = 0.68
C_AIR = 1500.0        # J/K: the air and light parts
C_MASS = 30000.0      # J/K: tub walls, rack, meat
H_AM = 40.0           # W/K: air <-> heavy parts
TAU_PAD = 90.0        # s
V_EFF = 0.35          # m3: box air + what walls and meat surfaces buffer
K_PUDDLE = 8.0        # g/h per kPa: the drip puddle on the tub floor (~0.06 m2 of water) evaporating


@dataclass
class Meat:
    start: float = 1545.0
    w: float = 1545.0
    tau0_h: float = 34.0       # inside-limited time constant at 25.5 C
    k_surface: float = 12.0    # g/h per kPa of vapour-pressure deficit (surface-limited)
    drip_g: float = 60.0       # marinade dripping off in the first hours: lost weight, but not into the air
    drip_tau_h: float = 2.0

    def floor(self, rh):
        """The weight the meat heads for at this humidity (effective, calibrated on batch 1)."""
        loss = 49.0 + 0.4 * (58.0 - rh)             # % lost at the floor
        return self.start * (1 - min(max(loss, 30.0), 65.0) / 100.0)

    def drips(self, hours):
        return self.drip_g / self.drip_tau_h * math.exp(-hours / self.drip_tau_h)

    def rate(self, t_air, rh, fan_pct):
        """g/h of water leaving the meat now."""
        vpd = max(0.0, esat_kpa(t_air) * (1 - rh / 100.0))
        surface = self.k_surface * vpd * (0.75 + 0.25 * min(fan_pct, 100) / 100.0)
        tau = self.tau0_h * 0.965 ** (t_air - 25.5)
        inside = max(0.0, (self.w - self.floor(rh)) / tau)
        return min(surface, inside)

    @property
    def loss(self):
        return (1 - self.w / self.start) * 100


class Box:
    """The tub: pads, air, heavy parts, and the water in its air."""

    def __init__(self, room, fan, t0, ah0):
        self.room, self.fan = room, fan
        self.pad = 0.0
        self.ta = t0
        self.tm = t0
        self.ah = ah0

    def step(self, heater_pct, fan_pct, meat_gph, s):
        tr, ahr = self.room.at(s)
        q = self.fan.q(fan_pct)
        g_vent = 0.335 * q
        self.pad += (HEATER_W * heater_pct / 100.0 - self.pad) * DT / TAU_PAD
        # walls: half of them straight from the air, half through the heavy parts
        d_ta = (self.pad - LATENT_W_PER_GH * meat_gph - (g_vent + G_WALL / 2) * (self.ta - tr)
                - H_AM * (self.ta - self.tm)) / C_AIR
        d_tm = (H_AM * (self.ta - self.tm) - (G_WALL / 2) * (self.tm - tr)) / C_MASS
        self.ta += d_ta * DT          # the air's time constant (~30 s) is safely over DT/2: plain steps are stable
        self.tm += d_tm * DT
        self.ah += (meat_gph + q * (ahr - self.ah)) / V_EFF * DT / H
        return self.ta, rh_from_ah(self.ta, self.ah)


# ---------------------------------------------------------------- firmware copies

class FirmwarePI:
    """Same maths as src/pi_controller.cpp (P + I, two anti-windup guards)."""

    def __init__(self, kp, ti_s, lo, hi):
        self.kp, self.ti, self.lo, self.hi = kp, ti_s, lo, hi
        self.i = self.p = self.out = 0.0
        self.starting, self.start_out = True, 0.0

    def start_from(self, out):
        self.start_out, self.starting = out, True

    def update(self, sp, meas, dt, integrate=True):
        err = sp - meas
        self.p = self.kp * err
        if self.starting:
            self.i = self.start_out - self.p
            self.starting = False
        elif integrate:
            step = self.kp / self.ti * err * dt
            want = self.p + self.i
            if not ((want >= self.hi and step > 0) or (want <= self.lo and step < 0)):
                self.i += step
        self.i = min(max(self.i, self.lo), self.hi)
        self.out = min(max(self.p + self.i, self.lo), self.hi)
        return self.out


class HeatBudgets:
    """v1.0 / v1.1's time limits: above 80 % 10 min, above 60 % 30 min, recovering 2x slower."""

    def __init__(self):
        self.used = {80: 0.0, 60: 0.0}
        self.maxs = {80: 600.0, 60: 1800.0}
        self.held = {80: False, 60: False}

    def limit(self):
        lim = 100
        for k in (80, 60):
            if self.held[k]:
                lim = min(lim, k)
        return lim

    def tick(self, applied, dt):
        for k in (80, 60):
            self.used[k] = max(0.0, self.used[k] + (dt if applied > k else -dt / 2))
            if not self.held[k] and self.used[k] >= self.maxs[k]:
                self.held[k] = True
            elif self.held[k] and self.used[k] <= 0:
                self.held[k] = False


@dataclass
class Phase:
    name: str
    aim: float           # 0 = no heat
    rh_lo: float
    rh_hi: float
    fan_min: int
    fan_max: int
    fan_start: int


@dataclass
class Variant:
    label: str
    limits: bool = False           # the heater's time limits (v1.0 / v1.1)
    d1_aim: float = 23.0           # Drying 1's aim; 0 = no heat
    caps: tuple = (100, 100, 100)  # the fan's ceiling per phase
    fan: str = "heatfirst"         # v1.0 | v1.1 | heatfirst | po
    boost_max: float = 0.0         # warm assist: up to this many C warmer when too damp
    boost_first: bool = False      # warm assist before more air (else after)
    drain: bool = False            # a drain hole: the drips leave the box instead of pooling


VARIANTS = [
    Variant("v1.0 batch 1", limits=True, caps=(60, 50, 40), fan="v1.0"),
    Variant("v1.1", limits=True, fan="v1.1"),
    Variant("no limits", fan="v1.1"),
    Variant("+heat first", fan="heatfirst"),
    Variant("+heat first +warm", fan="heatfirst", boost_max=2.0),
    Variant("+warm first", fan="heatfirst", boost_max=2.0, boost_first=True),
    Variant("P&O fan", fan="po"),
    Variant("P&O fan +warm", fan="po", boost_max=2.0),
    Variant("+heat first +warm, D1 no heat", fan="heatfirst", boost_max=2.0, d1_aim=0.0),
    Variant("v1.2 draft (26 Nov)", fan="v12a", boost_max=2.0),
    Variant("v1.2", fan="v12", boost_max=2.0),
    Variant("v1.2 + drain hole", fan="v12", boost_max=2.0, drain=True),
    Variant("v1.0 + drain hole", limits=True, caps=(60, 50, 40), fan="v1.0", drain=True),
]


def recipe(v):
    return [Phase("DRYING 1", v.d1_aim, 50, 60, 20, v.caps[0], 30), Phase("DRYING 2", 27.5, 40, 50, 20, v.caps[1], 25),
            Phase("FINISHING", 25.0, 45, 55, 20, v.caps[2], 20)]


class FanBrain:
    """The fan's humidity controller, one decision every 2 min on that 2 min's averages.

    v1.0       above the band +2 %, below -2 %, inside hold. Ceiling per phase.
    v1.1       steps double while the humidity keeps moving the wrong way; a dry
               cap; held (not raised) while the heater is maxed and the air too cold.
    heatfirst  as v1.1, but while the heater is flat out and the air is below its
               aim, more air only cools the box: the fan comes DOWN a step (one every
               3 decisions) and a heat cap stops it climbing back until the heater has
               room again.
    po         "perturb and observe": every 8 min a 4 % step, kept going the same way
               while the humidity improves, reversed when it got worse. Judged on the
               humidity the box will settle at: with the heater holding the aim, that's
               the water in the air at the aim temperature; with it flat out, the RH now.
    Warm assist (boost_max > 0): too damp and the heater has room to spare -> aim
               0.5 C warmer per decision, up to boost_max (warm air holds more water).
    """

    def __init__(self, v):
        self.v = v
        self.reset(None)

    def reset(self, ph):
        self.fan = ph.fan_start if ph else 0
        self.prev_rh = math.nan
        self.up = self.down = 2
        self.last_move = 0
        self.dry_cap = None
        self.heat_cap = None
        self.heat_wait = 0
        self.boost = 0.0
        self.po_dir, self.po_wait, self.po_ref = +1, 0, math.nan

    def decide(self, ph, rh, temp, aim, heater_avg, pi_at_max):
        v = self.v
        trend = 0.0 if math.isnan(self.prev_rh) else rh - self.prev_rh
        self.prev_rh = rh
        rising, falling = trend > 0.3, trend < -0.3
        mid = (ph.rh_lo + ph.rh_hi) / 2
        if self.dry_cap is not None and rh >= mid:
            self.dry_cap = None
        heats = aim > 0
        flat_out = heats and heater_avg >= 95.0 and temp < aim - 0.5
        room_to_spare = heats and heater_avg < 85.0 and temp > aim - 0.3

        if v.fan == "v1.0":
            nxt = self.fan + (2 if rh > ph.rh_hi else -2 if rh < ph.rh_lo else 0)
            self.fan = int(min(max(nxt, ph.fan_min), ph.fan_max))
            return

        if v.fan == "heatfirst":
            if self.heat_wait > 0:
                self.heat_wait -= 1
            if self.heat_cap is not None and (room_to_spare or not heats) and self.heat_wait == 0:
                self.heat_cap += 2
                if self.heat_cap >= ph.fan_max:
                    self.heat_cap = None

        ceiling = min(x for x in (ph.fan_max, self.heat_cap, self.dry_cap) if x is not None)
        nxt, move = self.fan, 0
        if rh > ph.rh_hi:
            self.down = 2
            warm_now = v.boost_max > 0 and room_to_spare and self.boost < v.boost_max
            if v.boost_first and warm_now:
                self.boost += 0.5
            elif v.fan == "heatfirst" and flat_out:
                if self.heat_wait == 0 and self.fan > ph.fan_min:
                    nxt -= 2
                    move = -1
                    self.heat_cap = nxt
                    self.heat_wait = 3
                elif self.fan <= ph.fan_min and self.boost > 0:
                    self.boost = max(0.0, self.boost - 0.5)
                self.up = 2
            elif v.fan == "v1.1" and pi_at_max and temp < aim - 0.5:
                self.up = 2
            elif v.fan == "po":
                metric = rh if (flat_out or not heats) else rh_from_ah(aim, ah_from_rh(temp, rh))
                if self.po_wait > 0:
                    self.po_wait -= 1
                else:
                    if not math.isnan(self.po_ref) and metric > self.po_ref + 0.2:
                        self.po_dir = -self.po_dir
                    if (self.po_dir > 0 and self.fan >= ceiling) or (self.po_dir < 0 and self.fan <= ph.fan_min):
                        self.po_dir = -self.po_dir
                        if warm_now:
                            self.boost += 0.5
                    nxt += 4 * self.po_dir
                    move = self.po_dir
                    self.po_ref = metric
                    self.po_wait = 3
                if v.boost_max > 0 and flat_out and self.fan <= ph.fan_min and self.boost > 0:
                    self.boost = max(0.0, self.boost - 0.5)
            else:
                if self.fan < ceiling:
                    self.up = min(self.up * 2, 16) if (self.last_move > 0 and rising) else 2
                    nxt += self.up
                    move = +1
                elif warm_now:
                    self.boost = min(v.boost_max, self.boost + 0.5)
        elif rh < ph.rh_lo:
            self.up = 2
            self.po_ref = math.nan
            if self.boost > 0:
                self.boost = max(0.0, self.boost - 0.5)
            else:
                self.down = min(self.down * 2, 16) if (self.last_move < 0 and falling) else 2
                nxt -= self.down
                move = -1
        else:
            self.up = self.down = 2
            self.po_ref = math.nan
            if self.boost > 0 and rh < mid:
                self.boost = max(0.0, self.boost - 0.5)
        self.boost = min(self.boost, v.boost_max)
        top = ceiling if move >= 0 else ph.fan_max
        self.fan = int(min(max(nxt, ph.fan_min), max(top, ph.fan_min)))
        if move < 0 and rh < ph.rh_lo:
            self.dry_cap = self.fan
        self.last_move = move

class Brain12a:
    """The FIRST v1.2 draft (2026-11-26, commit 1c1e4ce): heat first, checked and undone
    if it made it damper, then rest 30 min - but never MORE air while flat out. Kept to
    compare: a dripping puddle in a cool room showed the gap. One decision every
    2 min on that 2 min's averages; two outputs: the fan %, and a SHIFT of the
    air's aim (-shift_max .. +shift_max C).

    Too damp (above the band), one action per decision, in order:
      0. judging the last heat-first step (once its wait is over): damper than
         before it -> undo it, and heat-first rests 30 min
      1. the heater has room to spare -> aim 0.5 C warmer (warm air holds more water)
      2. the heater is flat out and the air below its aim -> LESS air (heat first)
      3. otherwise -> more air; the step doubles while the humidity keeps climbing
      4. flat out with the fan at its minimum -> take a warm shift back
    Too dry: 1. take back a warm shift  2. less air + a DRY CAP  3. aim cooler
    In the band: hold; a shift drifts back towards 0 from the safe side.
    """

    SHIFT_STEP = 0.5
    HEAT_WAIT = 3          # HEAT_FIRST_WAIT
    HEAT_REST = 15         # HEAT_FIRST_REST
    WORSE_RH = 0.3         # HEAT_FIRST_WORSE_RH
    SMALL, BIG = 2, 16     # fan steps

    def __init__(self, v):
        self.v = v
        self.reset(None)

    def reset(self, ph):
        self.fan = ph.fan_start if ph else 0
        self.prev_rh = math.nan
        self.up = self.down = self.SMALL
        self.last_move = 0
        self.dry_cap_on, self.dry_cap = False, 100
        self.heat_cap_on, self.heat_cap = False, 100
        self.heat_wait = self.heat_rest = 0
        self.heat_ref = math.nan
        self.boost = 0.0
        self.why = ""

    def ceiling(self, ph):
        c = ph.fan_max
        if self.heat_cap_on and self.heat_cap < c:
            c = self.heat_cap
        if self.dry_cap_on and self.dry_cap < c:
            c = self.dry_cap
        return c

    def decide(self, ph, rh, temp, aim, heater_avg, pi_at_max):
        smax = self.v.boost_max
        mid = (ph.rh_lo + ph.rh_hi) / 2
        trend = 0.0 if math.isnan(self.prev_rh) else rh - self.prev_rh
        self.prev_rh = rh
        rising, falling = trend > 0.3, trend < -0.3
        heats = aim > 0
        flat_out = heats and heater_avg >= 95.0 and temp < aim - 0.5
        spare = heats and heater_avg < 85.0 and temp > aim - 0.3
        if self.heat_wait > 0:
            self.heat_wait -= 1
        if self.heat_rest > 0:
            self.heat_rest -= 1
        if self.dry_cap_on and rh >= mid:
            self.dry_cap_on = False
        if self.heat_cap_on and spare and self.heat_wait == 0:
            self.heat_cap += self.SMALL
            if self.heat_cap >= ph.fan_max:
                self.heat_cap_on = False

        nxt, move = self.fan, 0
        if rh > ph.rh_hi:                                         # ---- too damp
            self.down = self.SMALL
            if not math.isnan(self.heat_ref) and self.heat_wait == 0:
                if rh > self.heat_ref + self.WORSE_RH:
                    nxt += self.SMALL
                    self.heat_cap = nxt
                    self.heat_rest = self.HEAT_REST
                self.heat_ref = math.nan
            elif spare and self.boost < smax:
                self.boost = min(self.boost + self.SHIFT_STEP, smax)
            elif flat_out and self.heat_rest == 0 and self.heat_wait == 0 and self.fan > ph.fan_min:
                nxt -= self.SMALL
                move = -1
                self.heat_cap_on = True
                self.heat_cap = max(nxt, ph.fan_min)
                self.heat_wait = self.HEAT_WAIT
                self.heat_ref = rh
            elif not flat_out and self.fan < self.ceiling(ph):
                self.up = min(self.up * 2, self.BIG) if (self.last_move > 0 and rising) else self.SMALL
                nxt += self.up
                move = +1
            elif flat_out and self.fan <= ph.fan_min and self.boost > 0:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            if move <= 0:
                self.up = self.SMALL
        elif rh < ph.rh_lo:                                       # ---- too dry
            self.up = self.SMALL
            self.heat_ref = math.nan
            if self.boost > 0:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            elif self.fan > ph.fan_min:
                self.down = min(self.down * 2, self.BIG) if (self.last_move < 0 and falling) else self.SMALL
                nxt -= self.down
                move = -1
            elif self.boost > -smax:
                self.boost = max(self.boost - self.SHIFT_STEP, -smax)
        else:                                                     # ---- in the band
            self.up = self.down = self.SMALL
            self.heat_ref = math.nan
            if self.boost > 0 and rh < mid:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            elif self.boost < 0 and rh > mid:
                self.boost = min(self.boost + self.SHIFT_STEP, 0.0)
        self.fan = int(min(max(nxt, ph.fan_min), max(self.ceiling(ph), ph.fan_min)))
        if move < 0 and rh < ph.rh_lo:
            self.dry_cap_on, self.dry_cap = True, self.fan
        self.last_move = move


class Brain12:
    """v1.2's humidity controller: a line-for-line copy of ClimateControl::decideFan()
    in src/climate_control.cpp - change one, change the other. As the first draft
    (Brain12a), plus AIR FIRST IN DRYING 1: the meat is wettest and dripping, the damp
    comes from inside the box, so no heat-first steps there - more air even while the
    heater is flat out. One decision every
    2 min on that 2 min's averages; two outputs: the fan %, and a SHIFT of the
    air's aim (-shift_max .. +shift_max C).

    Too damp (above the band), one action per decision, in order:
      0. judging the last heat-first step (once its wait is over): damper than
         before it -> undo it, and heat-first rests 30 min
      1. the heater has room to spare -> aim 0.5 C warmer (warm air holds more water)
      2. the heater is flat out and the air below its aim -> LESS air (heat first)
      3. otherwise -> more air; the step doubles while the humidity keeps climbing
      4. flat out with the fan at its minimum -> take a warm shift back
    Too dry: 1. take back a warm shift  2. less air + a DRY CAP  3. aim cooler
    In the band: hold; a shift drifts back towards 0 from the safe side.
    """

    SHIFT_STEP = 0.5
    HEAT_WAIT = 3          # HEAT_FIRST_WAIT
    HEAT_REST = 15         # HEAT_FIRST_REST
    WORSE_RH = 0.3         # HEAT_FIRST_WORSE_RH
    SMALL, BIG = 2, 16     # fan steps

    def __init__(self, v):
        self.v = v
        self.reset(None)

    def reset(self, ph):
        self.fan = ph.fan_start if ph else 0
        self.prev_rh = math.nan
        self.up = self.down = self.SMALL
        self.last_move = 0
        self.dry_cap_on, self.dry_cap = False, 100
        self.heat_cap_on, self.heat_cap = False, 100
        self.heat_wait = self.heat_rest = 0
        self.heat_ref = math.nan
        self.boost = 0.0
        self.why = ""

    def ceiling(self, ph):
        c = ph.fan_max
        if self.heat_cap_on and self.heat_cap < c:
            c = self.heat_cap
        if self.dry_cap_on and self.dry_cap < c:
            c = self.dry_cap
        return c

    def decide(self, ph, rh, temp, aim, heater_avg, pi_at_max):
        smax = self.v.boost_max
        mid = (ph.rh_lo + ph.rh_hi) / 2
        trend = 0.0 if math.isnan(self.prev_rh) else rh - self.prev_rh
        self.prev_rh = rh
        rising, falling = trend > 0.3, trend < -0.3
        heats = aim > 0
        flat_out = heats and heater_avg >= 95.0 and temp < aim - 0.5
        spare = heats and heater_avg < 85.0 and temp > aim - 0.3
        heat_first = flat_out and ph.name != "DRYING 1"
        if self.heat_wait > 0:
            self.heat_wait -= 1
        if self.heat_rest > 0:
            self.heat_rest -= 1
        if self.dry_cap_on and rh >= mid:
            self.dry_cap_on = False
        if self.heat_cap_on and spare and self.heat_wait == 0:
            self.heat_cap += self.SMALL
            if self.heat_cap >= ph.fan_max:
                self.heat_cap_on = False

        nxt, move = self.fan, 0
        if rh > ph.rh_hi:                                         # ---- too damp
            self.down = self.SMALL
            if not math.isnan(self.heat_ref) and self.heat_wait == 0:
                if rh > self.heat_ref + self.WORSE_RH:
                    nxt += self.SMALL
                    self.heat_cap = nxt
                    self.heat_rest = self.HEAT_REST
                self.heat_ref = math.nan
            elif spare and self.boost < smax:
                self.boost = min(self.boost + self.SHIFT_STEP, smax)
            elif heat_first and self.heat_rest == 0 and self.heat_wait == 0 and self.fan > ph.fan_min:
                nxt -= self.SMALL
                move = -1
                self.heat_cap_on = True
                self.heat_cap = max(nxt, ph.fan_min)
                self.heat_wait = self.HEAT_WAIT
                self.heat_ref = rh
            elif not heat_first and self.fan < self.ceiling(ph):
                self.up = min(self.up * 2, self.BIG) if (self.last_move > 0 and rising) else self.SMALL
                nxt += self.up
                move = +1
            elif flat_out and self.fan <= ph.fan_min and self.boost > 0:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            if move <= 0:
                self.up = self.SMALL
        elif rh < ph.rh_lo:                                       # ---- too dry
            self.up = self.SMALL
            self.heat_ref = math.nan
            if self.boost > 0:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            elif self.fan > ph.fan_min:
                self.down = min(self.down * 2, self.BIG) if (self.last_move < 0 and falling) else self.SMALL
                nxt -= self.down
                move = -1
            elif self.boost > -smax:
                self.boost = max(self.boost - self.SHIFT_STEP, -smax)
        else:                                                     # ---- in the band
            self.up = self.down = self.SMALL
            self.heat_ref = math.nan
            if self.boost > 0 and rh < mid:
                self.boost = max(self.boost - self.SHIFT_STEP, 0.0)
            elif self.boost < 0 and rh > mid:
                self.boost = min(self.boost + self.SHIFT_STEP, 0.0)
        self.fan = int(min(max(nxt, ph.fan_min), max(self.ceiling(ph), ph.fan_min)))
        if move < 0 and rh < ph.rh_lo:
            self.dry_cap_on, self.dry_cap = True, self.fan
        self.last_move = move



# ---------------------------------------------------------------- one batch

@dataclass
class Result:
    label: str
    hours: float = 0.0
    d2_end_h: float = math.nan
    t45_h: float = math.nan
    loss_at: dict = field(default_factory=dict)
    rh_in_band: dict = field(default_factory=dict)
    rh_mean: dict = field(default_factory=dict)
    t_mean: dict = field(default_factory=dict)
    too_dry_pct: float = 0.0
    t_max: float = 0.0
    kwh: float = 0.0
    fan_mean: float = 0.0
    trace: list = field(default_factory=list)


def run_batch(v, room, fan_model, max_h=120.0, target=52.0, d2_goal=0.8, trace_every=60):
    phases = recipe(v)
    meat = Meat()
    t0, ah0 = room.at(0)
    box = Box(room, fan_model, t0, ah0)
    budgets = HeatBudgets() if v.limits else None
    pi = FirmwarePI(20.0, 15 * 60.0, 0.0, 100.0)
    brain = Brain12(v) if v.fan == "v12" else Brain12a(v) if v.fan == "v12a" else FanBrain(v)
    res = Result(v.label)
    phase_i, phase_start = 0, 0.0
    brain.reset(phases[0])
    ta, rh = box.ta, rh_from_ah(box.ta, box.ah)
    heater_sum, heater_n = 0.0, 0
    rh_acc, t_acc, n_acc = 0.0, 0.0, 0
    stats = {p.name: [0, 0, 0.0, 0.0] for p in phases}
    fan_total, too_dry, n_dry = 0.0, 0, 0
    puddle = 0.0
    steps = int(max_h * H / DT)
    for k in range(steps):
        s = k * DT
        ph = phases[phase_i]
        aim = min(max(ph.aim + brain.boost, min(ph.aim, 18.0)), max(ph.aim, 30.0)) if ph.aim > 0 else 0.0
        if aim > 0:
            if budgets:
                pi.hi = budgets.limit()
            heater = pi.update(aim, ta, DT)
        else:
            heater = 0.0
            pi.start_from(0.0)
        applied = min(heater, budgets.limit()) if budgets else heater
        if budgets:
            budgets.tick(applied, DT)
        heater_sum += applied
        heater_n += 1
        rh_acc += rh
        t_acc += ta
        n_acc += 1
        if n_acc >= 12:                       # 2 min
            brain.decide(ph, rh_acc / n_acc, t_acc / n_acc, aim, heater_sum / heater_n, pi.out >= pi.hi - 1e-6)
            rh_acc = t_acc = 0.0
            n_acc = 0
            heater_sum, heater_n = 0.0, 0
        fan = brain.fan
        m = meat.rate(ta, rh, fan)
        drip = meat.drips(s / H)
        meat.w -= (m + drip) * DT / H
        if not v.drain:
            puddle += drip * DT / H            # the drips pool on the floor...
        mp = 0.0
        if puddle > 0:                         # ...and evaporate back into the air
            mp = min(puddle * H / DT, K_PUDDLE * max(0.0, esat_kpa(ta) * (1 - rh / 100)))
            puddle -= mp * DT / H
        ta, rh = box.step(applied, fan, m + mp, s)
        res.kwh += HEATER_W * applied / 100.0 * DT / 3.6e6
        fan_total += fan
        res.t_max = max(res.t_max, ta)
        st = stats[ph.name]
        st[0] += 1
        st[1] += ph.rh_lo <= rh <= ph.rh_hi
        st[2] += rh
        st[3] += ta
        if phase_i > 0:
            n_dry += 1
            too_dry += rh < ph.rh_lo
        if math.isnan(res.t45_h) and meat.loss >= 45.0:
            res.t45_h = s / H
        if k % trace_every == 0:
            res.trace.append((s / H, ph.name, ta, rh, applied, fan, meat.loss, aim))
        hrs = (s - phase_start) / H
        if phase_i == 0 and hrs >= 12:
            phase_i, phase_start = 1, s
            brain.reset(phases[1])
        elif phase_i == 1 and meat.loss >= target * d2_goal:
            res.d2_end_h = s / H
            phase_i, phase_start = 2, s
            brain.reset(phases[2])
        elif phase_i == 2 and meat.loss >= target:
            break
        for mark in (72, 96, 120):
            if abs(s / H - mark) < DT / H / 2:
                res.loss_at[mark] = meat.loss
    res.hours = s / H
    res.loss_at["end"] = meat.loss
    res.fan_mean = fan_total / (k + 1)
    res.too_dry_pct = too_dry / max(n_dry, 1) * 100
    for name, (n, inb, rs, ts) in stats.items():
        if n:
            res.rh_in_band[name] = inb / n * 100
            res.rh_mean[name] = rs / n
            res.t_mean[name] = ts / n
    return res


# ---------------------------------------------------------------- batch 1's own weather

class ReplayRoom:
    """The room batch 1 really had, worked out BACKWARDS from its log with the box
    model: what room air would make this box, with this heater and fan, sit at the
    temperature and humidity it logged?
      room temperature = box - (heater watts - evaporation cooling) / heat-loss conductance
      room water       = box water - (meat + puddle water) / airflow
    Both smoothed over an hour (the heavy parts make the box lag). After the log
    ends, the last day repeats."""

    def __init__(self, path, fan_model):
        import pandas as pd
        df = pd.read_csv(path)
        df = df[(df.phase != "DONE") & (df.batch_s / H <= 88.6)].reset_index(drop=True)
        meat = Meat()
        puddle = 0.0
        tr, ahr = [], []
        g_walls = G_WALL / 2 + (H_AM * G_WALL / 2) / (H_AM + G_WALL / 2)
        for _, r in df.iterrows():
            m = meat.rate(r.temp_c, r.rh_pct, r.fan_pct)
            drip = meat.drips(r.batch_s / H)
            meat.w -= (m + drip) * 60 / H
            puddle += drip * 60 / H
            mp = 0.0
            if puddle > 0:
                mp = min(puddle * H / 60, K_PUDDLE * max(0.0, esat_kpa(r.temp_c) * (1 - r.rh_pct / 100)))
                puddle -= mp * 60 / H
            q = fan_model.q(r.fan_pct)
            g = 0.335 * q + g_walls
            tr.append((r.heater_pct / 100 * HEATER_W - LATENT_W_PER_GH * (m + mp), g, r.temp_c))
            ahr.append(ah_from_rh(r.temp_c, r.rh_pct) - (m + mp) / q)
        p = pd.Series([x[0] for x in tr]).rolling(60, center=True, min_periods=1).mean()
        gg = pd.Series([x[1] for x in tr]).rolling(60, center=True, min_periods=1).mean()
        tb = pd.Series([x[2] for x in tr]).rolling(60, center=True, min_periods=1).mean()
        self.t = (tb - p / gg).to_numpy()
        self.ah = pd.Series(ahr).rolling(30, center=True, min_periods=1).mean().to_numpy()
        self.s = df.batch_s.to_numpy(dtype=float)
        self.name = "batch 1's room"
        self.log = df

    def at(self, s):
        end = self.s[-1]
        if s > end:                                   # after the log: the last day again
            s = end - 24 * H + (s - end) % (24 * H)
        return float(np.interp(s, self.s, self.t)), float(np.interp(s, self.s, self.ah))


def replay_batch1(path, out=None):
    """Batch 1's weather, through batch 1's firmware (does the model reproduce what
    really happened?) and through v1.2 (what would have happened instead?)."""
    import pandas as pd
    v10 = [v for v in VARIANTS if v.label == "v1.0 batch 1"][0]
    v12 = [v for v in VARIANTS if v.label == "v1.2"][0]
    v12d = [v for v in VARIANTS if v.label == "v1.2 + drain hole"][0]
    real = pd.read_csv(path)
    real = real[(real.phase != "DONE") & (real.batch_s / H <= 88.6)]
    real_h = real.batch_s.to_numpy() / H
    nan = float("nan")
    results = {}
    for fan_model in FANS:
        room = ReplayRoom(path, fan_model)
        print(f"\n=== batch 1's weather, {fan_model.name} fan "
              f"(room {np.nanmin(room.t):.1f}-{np.nanmax(room.t):.1f} C, water {np.nanmin(room.ah):.1f}-{np.nanmax(room.ah):.1f} g/m3)")
        for v in (v10, v12, v12d):
            r = run_batch(v, room, fan_model, max_h=150.0, trace_every=6)
            tr = np.array([(t[0], t[2], t[3], t[4], t[5], t[6]) for t in r.trace])
            # the loss when the strip came off (88.7 h), and when 45/48/50/52 % were reached
            def at_h(h):
                i = np.argmin(abs(tr[:, 0] - h))
                return tr[i, 5]
            def reach(pct):
                k = np.where(tr[:, 5] >= pct)[0]
                return tr[k[0], 0] if len(k) else nan
            hourly = tr[::60]                           # every hour (trace every minute)
            gain24 = hourly[24:, 5] - hourly[:-24, 5]
            fin = r.d2_end_h if not np.isnan(r.d2_end_h) else 150
            stall = [hourly[24 + i, 0] for i in range(len(gain24))
                     if hourly[24 + i, 0] > fin + 9 and gain24[i] < 1.5]
            stall_h = stall[0] if stall else nan
            line = (f"  {v.label:20s} D2 ends {r.d2_end_h:5.1f} h | lost at 88.7 h {at_h(88.7):5.1f} % | "
                    f"45 % at {reach(45):5.1f} h, 48 % at {reach(48):5.1f} h, 50 % at {reach(50):5.1f} h, 52 % at {reach(52):5.1f} h | "
                    f"stalls ~{stall_h:5.1f} h at {at_h(stall_h) if not np.isnan(stall_h) else nan:4.1f} % | "
                    f"D2: {r.t_mean['DRYING 2']:4.1f} C {r.rh_mean['DRYING 2']:4.1f} % | {r.kwh:.1f} kWh")
            print(line)
            if v is v10:
                # how close is the model to the real batch 1?
                st = np.interp(real_h, tr[:, 0], tr[:, 1])
                srh = np.interp(real_h, tr[:, 0], tr[:, 2])
                sl = np.interp(real_h, tr[:, 0], tr[:, 5])
                ok = ~np.isnan(real.loss_pct.to_numpy())
                print(f"    check vs the real batch 1: air {np.sqrt(np.mean((st - real.temp_c) ** 2)):.2f} C rms, "
                      f"humidity {np.sqrt(np.mean((srh - real.rh_pct) ** 2)):.1f} % rms, "
                      f"% lost {np.sqrt(np.mean((sl[ok] - real.loss_pct.to_numpy()[ok]) ** 2)):.2f} points rms; "
                      f"real Drying 2 ended at 71.1 h")
            results[(fan_model.name, v.label)] = tr
    if out:
        plot_replay(results, real, out)


def plot_replay(results, real, out):
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams.update({"font.size": 9, "axes.spines.top": False, "axes.spines.right": False,
                         "axes.grid": True, "grid.color": "#DCD5CC", "grid.linewidth": 0.6})
    fig, ax = plt.subplots(5, 1, figsize=(11, 13), sharex=True)
    rh = real.batch_s / H
    real_cols = (real.temp_c, real.rh_pct, real.heater_pct.rolling(10, min_periods=1).mean(), real.fan_pct, real.loss_pct)
    for i, col in enumerate(real_cols):
        ax[i].plot(rh, col, color="#9A8F88", lw=2.2, alpha=0.55, label="batch 1, real (v1.0)")
    for name, colour in (("v1.0 batch 1", "#3A68A8"), ("v1.2", "#7A1F24")):
        tr = results[("weak", name)]
        lab = "model, v1.0 (check)" if name.startswith("v1.0") else "model, v1.2"
        for i, k in enumerate((1, 2, 3, 4, 5)):
            y = tr[:, k] if k != 3 else np.convolve(tr[:, k], np.ones(10) / 10, mode="same")
            ax[i].plot(tr[:, 0], y, color=colour, lw=1.1, label=lab)
    for a, t in zip(ax, ("Air temperature, C", "Humidity, % RH", "Heater, % (10-min average)", "Fan, %", "Weight lost, %")):
        a.set_title(t, loc="left", fontsize=10, fontweight="bold")
    ax[4].axhline(52, color="#4C7A38", lw=0.9, ls="--")
    ax[4].text(149, 52.3, "MEDIUM target 52 %", ha="right", va="bottom", fontsize=8, color="#4C7A38")
    ax[4].axvline(88.7, color="#675E58", lw=0.8, ls=":")
    ax[4].text(88.9, 5, "strip taken off\n(real batch)", fontsize=8, color="#675E58")
    ax[0].legend(loc="lower right", frameon=False)
    ax[-1].set_xlabel("hours since START  -  batch 1's own weather, rebuilt from its log (weak-fan model)")
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    print("saved", out)



def check_against_batch1(path):
    """The meat model fed batch 1's real air: does it reproduce the weight curve?"""
    import pandas as pd
    df = pd.read_csv(path)
    meat = Meat()
    errs = []
    for _, r in df.iterrows():
        if r.phase == "DONE" or r.batch_s / H > 88.6:
            break
        if not math.isnan(r.loss_pct):
            real = 1545.0 * (1 - r.loss_pct / 100)
            errs.append((r.batch_s / H, meat.w - real))
        meat.w -= (meat.rate(r.temp_c, r.rh_pct, r.fan_pct) + meat.drips(r.batch_s / H)) * 60 / H
    e = np.array(errs)
    for h in (12, 24, 48, 72, 88):
        i = np.argmin(abs(e[:, 0] - h))
        print(f"  {h:3d} h: model - real = {e[i, 1]:+6.1f} g")
    print(f"  worst {abs(e[:, 1]).max():.1f} g, rms {np.sqrt((e[:, 1] ** 2).mean()):.1f} g")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--plot", action="store_true")
    ap.add_argument("--check", metavar="CSV", help="batch log to check the meat model against")
    ap.add_argument("--hours", type=float, default=120.0)
    ap.add_argument("--batch1", metavar="CSV", help="batch 1's log: rebuild its weather, replay v1.0 (a check) and v1.2")
    ap.add_argument("--only", help="comma-separated variant numbers (0-based) to run")
    ap.add_argument("--out", default="climate_sim.png", help="where --plot saves its chart")
    args = ap.parse_args()
    if args.check:
        check_against_batch1(args.check)
        return
    if args.batch1:
        replay_batch1(args.batch1, args.out if args.plot else None)
        return
    chosen = [VARIANTS[int(i)] for i in args.only.split(",")] if args.only else VARIANTS
    nan = float("nan")
    traces = {}
    score = {v.label: [] for v in chosen}
    for room in ROOMS:
        for fan_model in FANS:
            print(f"\n{room.name} room, {fan_model.name} fan")
            print(f"  {'variant':30s} {'45% at':>6s} {'D2 end':>6s} {'@96h':>5s} | {'RH D2':>5s} {'in band D1/D2/F':>15s} {'dry%':>4s} | "
                  f"{'T D2':>4s} {'Tmax':>4s} | {'kWh':>4s} {'fan':>3s}")
            for v in chosen:
                r = run_batch(v, room, fan_model, max_h=args.hours)
                inb = "/".join(f"{r.rh_in_band.get(p, nan):3.0f}" for p in ("DRYING 1", "DRYING 2", "FINISHING"))
                print(f"  {v.label:30s} {r.t45_h:6.1f} {r.d2_end_h:6.1f} {r.loss_at.get(96, nan):5.1f} | "
                      f"{r.rh_mean.get('DRYING 2', nan):5.1f} {inb:>15s} {r.too_dry_pct:4.0f} | "
                      f"{r.t_mean.get('DRYING 2', nan):4.1f} {r.t_max:4.1f} | {r.kwh:4.1f} {r.fan_mean:3.0f}")
                traces[(room.name, fan_model.name, v.label)] = r.trace
                score[v.label].append(r.t45_h if not math.isnan(r.t45_h) else args.hours + 20)
    print("\nAverage hours to 45 % lost over every room and fan (lower is better; not reached = max + 20):")
    for label, hs in score.items():
        print(f"  {label:30s} {np.mean(hs):6.1f} h")
    if args.plot:
        plot(traces, chosen, out=args.out)


def plot(traces, chosen, room="batch-1 humid", fan="weak", out="climate_sim.png"):
    """One room, one fan, each chosen controller: the air, humidity, heater, fan and % lost."""
    import matplotlib
    matplotlib.use("Agg")
    import matplotlib.pyplot as plt
    plt.rcParams.update({"font.size": 9, "axes.spines.top": False, "axes.spines.right": False,
                         "axes.grid": True, "grid.color": "#DCD5CC", "grid.linewidth": 0.6})
    fig, ax = plt.subplots(5, 1, figsize=(11, 13), sharex=True)
    palette = ["#9A8F88", "#3A68A8", "#7A1F24", "#C27F1F", "#4C7A38", "#1E1A18"]
    for n, v in enumerate(chosen[:6]):
        tr = np.array([(t[0], t[2], t[3], t[4], t[5], t[6], t[7]) for t in traces[(room, fan, v.label)]])
        for i, col in enumerate((1, 2, 3, 4, 5)):
            ax[i].plot(tr[:, 0], tr[:, col], color=palette[n], lw=1.2 if n == len(chosen) - 1 else 0.9, label=v.label)
    titles = ("Air temperature, C", "Humidity, % RH", "Heater, %", "Fan, %", "Weight lost, %")
    for a, t in zip(ax, titles):
        a.set_title(t, loc="left", fontsize=10, fontweight="bold")
    ax[1].axhspan(40, 50, color="#3A68A8", alpha=0.08, lw=0)
    ax[4].axhline(45, color="#675E58", lw=0.8, ls="--")
    ax[0].legend(loc="lower right", frameon=False)
    ax[-1].set_xlabel(f"hours  -  simulated: {room} room, {fan} fan")
    fig.tight_layout()
    fig.savefig(out, dpi=120)
    print("saved", out)


if __name__ == "__main__":
    main()
