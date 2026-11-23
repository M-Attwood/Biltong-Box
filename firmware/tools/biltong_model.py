"""Shared maths for the biltong PC tools.

1. BoxModel - the tub as a heat model in two or three parts:
     pads (optional lag): dP/dt  = (u - P) / tau_p       the heat the pads give lags the heater %
     air  (fast, small):  dTa/dt = b*P - (g0 + gf*fan)*(Ta - Troom) - h*(Ta - Tm)
     mass (slow, big):    dTm/dt = c*(Ta - Tm)
   u = heater %, fan = fan %. Ta is what the SHT41 measures. Tm stands for
   everything heavy that soaks up heat (tub walls, hook board, meat).
   tau_p = 0 means no pad lag (P = u): the original two-part model. The real
   box (quick test, 2026-11-20) clearly lags - the air waited ~1 min to move,
   and kept warming after the heater went off - so fits use the three parts.
   Rates are per second; the box never needs to know its watts or joules.

2. FirmwarePI - a line-for-line copy of src/pi_controller.cpp, so the PC
   simulates exactly what the box will do.

3. closed_loop() - the check-test scenario on a model with given PI gains,
   and step_metrics() to score it.
"""

import numpy as np
from scipy.linalg import expm

DT = 10.0  # seconds per log row / per PI step (TEST_ROW_SAMPLES x 1 s)


class BoxModel:
    def __init__(self, b, g0, gf, h, c, tau_p=0.0):
        self.b, self.g0, self.gf, self.h, self.c, self.tau_p = b, g0, gf, h, c, tau_p
        self.n = 3 if tau_p > 0 else 2          # how many parts (states)
        self.air = 1 if tau_p > 0 else 0        # which state is the air (what the sensor reads)
        self._cache = {}

    def _continuous(self, fan):
        """The equations as matrices: dx/dt = A x + B [u, Troom]."""
        g = self.g0 + self.gf * fan
        if self.n == 2:                          # x = [Ta, Tm]
            A = np.array([[-g - self.h, self.h],
                          [self.c,     -self.c]])
            B = np.array([[self.b, g],
                          [0.0,    0.0]])
        else:                                    # x = [P, Ta, Tm]
            A = np.array([[-1 / self.tau_p, 0.0,          0.0],
                          [self.b,          -g - self.h,  self.h],
                          [0.0,             self.c,      -self.c]])
            B = np.array([[1 / self.tau_p, 0.0],
                          [0.0,            g],
                          [0.0,            0.0]])
        return A, B

    # Exact step-to-step matrices for a constant fan speed over DT seconds:
    #   x[k+1] = Ad x[k] + Bd [u, Troom]
    # (the "matrix exponential" turns the continuous equations into exact
    # 10-second jumps - no small-step error, however fast the air part is).
    def matrices(self, fan, dt=DT):
        key = (round(fan, 3), dt)
        if key not in self._cache:
            A, B = self._continuous(fan)
            n = self.n
            M = np.zeros((n + 2, n + 2))
            M[:n, :n] = A
            M[:n, n:] = B
            E = expm(M * dt)
            self._cache[key] = (E[:n, :n], E[:n, n:])
        return self._cache[key]

    def lift(self, u, fan):
        """Steady-state air temperature above the room, in C. (The pad lag
        delays the heat but doesn't change where it ends up.)"""
        return self.b * u / (self.g0 + self.gf * fan)

    def time_constants(self, fan):
        """The air and heavy-part time constants (fast, slow) in seconds - not the pad lag."""
        g = self.g0 + self.gf * fan
        A = np.array([[-g - self.h, self.h], [self.c, -self.c]])
        lam = np.linalg.eigvals(A).real
        return tuple(sorted(-1.0 / lam))

    def start_state(self, ta0, tm0=None, pad0=0.0):
        x = [ta0, ta0 if tm0 is None else tm0]
        return np.array([pad0] + x if self.n == 3 else x, dtype=float)

    def simulate(self, u, fan, troom, ta0, tm0=None):
        """Air temperature for each step. u, fan, troom: arrays (one value per DT).
        Starts from rest: the pads cold (not yet heating), the heavy parts at ta0."""
        n = len(u)
        x = self.start_state(ta0, tm0)
        ta = np.empty(n)
        for k in range(n):
            ta[k] = x[self.air]
            Ad, Bd = self.matrices(fan[k])
            x = Ad @ x + Bd @ np.array([u[k], troom[k]])
        return ta

    def params(self):
        return dict(b=self.b, g0=self.g0, gf=self.gf, h=self.h, c=self.c, tau_p=self.tau_p)


class FirmwarePI:
    """Same maths as src/pi_controller.cpp (P + I, two anti-windup guards)."""

    def __init__(self, kp, ti_s, out_min, out_max):
        self.kp, self.ti, self.lo, self.hi = kp, ti_s, out_min, out_max
        self.i = 0.0
        self.p = 0.0
        self.out = 0.0
        self.starting = True
        self.start_out = 0.0

    def start_from(self, output):
        self.start_out = output
        self.starting = True

    def update(self, setpoint, measured, dt, integrate=True):
        error = setpoint - measured
        self.p = self.kp * error
        if self.starting:
            self.i = self.start_out - self.p
            self.starting = False
        elif integrate:
            step = self.kp / self.ti * error * dt
            wanted = self.p + self.i
            pushing_up = wanted >= self.hi and step > 0
            pushing_down = wanted <= self.lo and step < 0
            if not (pushing_up or pushing_down):
                self.i += step
        self.i = min(max(self.i, self.lo), self.hi)
        self.out = min(max(self.p + self.i, self.lo), self.hi)
        return self.out


def closed_loop(model, kp, ti_s, cap, aim, fan, troom, t0, gain=1.0, heater_lag_s=0.0, delay_steps=0):
    """Simulate the firmware PI holding `aim` (one value per DT step).
    Returns (air temperature, heater %) arrays.

    The last three let us make the box deliberately WORSE than the model, to
    check gains are safe on a box that isn't exactly like the model:
      gain          heat has this many times more effect than the model says
      heater_lag_s  the pads take this long (time constant) to warm up
      delay_steps   the sensor sees the air this many 10-s steps late
    """
    pi = FirmwarePI(kp, ti_s, 0.0, cap)
    pi.start_from(0.0)
    n = len(aim)
    x = model.start_state(t0)
    ta = np.empty(n)
    heat = np.empty(n)
    seen = [t0] * (delay_steps + 1)        # what the sensor reports, oldest first
    pad = 0.0                              # EXTRA pad lag on top of the model's own
    lag = np.exp(-DT / heater_lag_s) if heater_lag_s > 0 else 0.0
    for k in range(n):
        ta[k] = x[model.air]
        seen.append(x[model.air])
        measured = seen.pop(0)
        # The box averages the last 10 s, then takes one PI step, then the
        # heater runs that % (rounded to a whole %) for the next 10 s.
        u = int(np.floor(pi.update(aim[k], measured, DT) + 0.5))
        heat[k] = u
        pad = lag * pad + (1.0 - lag) * u
        Ad, Bd = model.matrices(fan[k])
        x = Ad @ x + Bd @ np.array([gain * pad, troom[k]])
    return ta, heat


def sensitivity_peak(model, kp, ti_s, fan=20.0, gain=1.0, heater_lag_s=0.0, delay_steps=0):
    """Ms: the biggest factor by which the closed loop AMPLIFIES a disturbance,
    at any frequency. A standard robustness measure: Ms <= 1.6 guarantees a
    gain margin of at least 2.7x and a phase margin of at least 36 degrees.

    Built from the same 10-s steps as closed_loop(): the plant (model, pad lag,
    sensor delay) and the firmware PI, as transfer functions in z, evaluated
    around the unit circle z = e^(jw)."""
    Ad, Bd = model.matrices(fan)
    b = Bd[:, 0]
    w = np.logspace(-6, np.log10(np.pi), 3000)          # radians per 10-s step
    z = np.exp(1j * w)
    # Air temperature from heat, one step later: the air row of (zI - Ad)^-1 b,
    # solved for every frequency at once ("batched" linear solve).
    n = model.n
    zI_A = z[:, None, None] * np.eye(n)[None, :, :] - Ad[None, :, :]
    plant = np.linalg.solve(zI_A, np.broadcast_to(b, (len(z), n))[..., None])[:, model.air, 0]
    if heater_lag_s > 0:
        a = np.exp(-DT / heater_lag_s)
        plant = plant * (1 - a) / (1 - a / z)
    plant = plant * gain * z ** (-delay_steps)
    pi = kp + kp * DT / ti_s / (1 - 1 / z)               # P + I, the integral including this step
    loop = pi * plant
    return float(np.max(np.abs(1.0 / (1.0 + loop))))


# The pessimistic boxes every pair of gains must also behave on (see tune()).
# Real pads, sensor placement, and meat add lags the fitted model can't see.
ROBUST_CASES = [
    dict(gain=1.0, heater_lag_s=0.0,   delay_steps=0),   # the fitted model itself
    dict(gain=1.0, heater_lag_s=120.0, delay_steps=0),   # pads 2 min slow to warm
    dict(gain=1.5, heater_lag_s=90.0,  delay_steps=3),   # 50 % stronger heat, slow pads, 30 s late sensor
    dict(gain=0.7, heater_lag_s=60.0,  delay_steps=6),   # weaker heat, 1 min late sensor
]


def check_scenario(base_c, reach_c, hours=6.0):
    """The check test (test_run.cpp CHECK_TEST) as arrays, after its base step:
    aim base + 60 % of reach for 2 h (fan 20), same aim with fan 45 for 1.5 h,
    then base + 30 % of reach for 1.5 h (fan 20). Plus 1 h extra on the first step
    so slow gains have time to show."""
    seg = [(3.0, 0.6, 20), (1.5, 0.6, 45), (1.5, 0.3, 20)]
    aim, fan, marks = [], [], []
    for h, frac, f in seg:
        marks.append(len(aim))
        n = int(h * 3600 / DT)
        aim += [base_c + frac * reach_c] * n
        fan += [f] * n
    return np.array(aim), np.array(fan, dtype=float), marks


def step_metrics(temp, aim, start, end, band):
    """Score one setpoint segment [start, end) of a closed-loop run.
    overshoot: how far past the aim it went (in the direction of the step), C
    settle_min: minutes until it stays within +-band of the aim (None = never)
    ss_error:   mean (temp - aim) over the segment's last quarter (at most 30 min), C -
                late enough that a 45-min step has finished settling"""
    t = temp[start:end]
    a = aim[start:end]
    going_up = a[0] >= t[0]
    over = (t - a) if going_up else (a - t)
    overshoot = max(0.0, float(np.max(over)))
    outside = np.abs(t - a) > band
    if outside[-1]:
        settle = None
    else:
        idx = np.where(outside)[0]
        settle = 0.0 if len(idx) == 0 else (idx[-1] + 1) * DT / 60.0
    last = max(1, min(int(1800 / DT), len(t) // 4))
    ss = float(np.mean(t[-last:] - a[-last:]))
    return dict(overshoot=overshoot, settle_min=settle, ss_error=ss)
