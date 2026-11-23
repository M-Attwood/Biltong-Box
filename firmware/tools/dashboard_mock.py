"""dashboard_mock.py - try the dashboard and Under the hood pages on a PC, without the box.

It pretends to be the box: it serves the pages straight out of
include/web_page.h, include/web_hood.h and include/web_css.h, plus made-up
answers for every /api/... address (a 40-hour batch, 1 row every 5 minutes).
The controls and settings work too: they change the pretend box's state, and
the settings are range-checked like the real ones. A firmware update (v1.2.0)
is acted out: downloading, installed, on trial. The log grows a row every 10 s
and /log takes &from=N, like the real box. Use it to see page changes before
uploading, and behind tools/remote_test/ to try the remote pages.

    python tools/dashboard_mock.py          then open http://localhost:8765
    python tools/dashboard_mock.py 9000     another port
"""

import json
import math
import random
import re
import sys
import time
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer
from pathlib import Path
from urllib.parse import parse_qs, urlparse

HERE = Path(__file__).resolve().parent
INCLUDE = HERE.parent / "include"
START_G = 2480.0
STARTED = time.time()


def raw_string(header, tag):
    """The text between R"TAG( and )TAG" in a header (read fresh each time)."""
    text = (INCLUDE / header).read_text(encoding="utf-8")
    return re.search(r'R"%s\((.*)\)%s"' % (tag, tag), text, re.S).group(1).encode("utf-8")


# ---- the pretend box's state: what the controls and settings change ----
SETTINGS = [
    # key, group, label, unit, min, max, step, dp, default
    ("d1_aim", "Drying 1 (surface)", "Air aim", "°C", 18, 32, 0.5, 1, 23.0),
    ("d1_rhlo", "Drying 1 (surface)", "Humidity band, low", "%", 30, 85, 1, 0, 50),
    ("d1_rhhi", "Drying 1 (surface)", "Humidity band, high", "%", 35, 90, 1, 0, 60),
    ("d1_fanmin", "Drying 1 (surface)", "Fan minimum", "%", 15, 60, 1, 0, 20),
    ("d2_aim", "Drying 2", "Air aim", "°C", 18, 32, 0.5, 1, 27.5),
    ("d2_rhlo", "Drying 2", "Humidity band, low", "%", 30, 85, 1, 0, 40),
    ("d2_rhhi", "Drying 2", "Humidity band, high", "%", 35, 90, 1, 0, 50),
    ("d2_fanmin", "Drying 2", "Fan minimum", "%", 15, 60, 1, 0, 20),
    ("fi_aim", "Finishing", "Air aim", "°C", 18, 32, 0.5, 1, 25.0),
    ("fi_rhlo", "Finishing", "Humidity band, low", "%", 30, 85, 1, 0, 45),
    ("fi_rhhi", "Finishing", "Humidity band, high", "%", 35, 90, 1, 0, 55),
    ("fi_fanmin", "Finishing", "Fan minimum", "%", 15, 60, 1, 0, 20),
    ("loss_wet", "Profiles and phases", "WET: weight to lose", "%", 30, 70, 1, 0, 45),
    ("loss_med", "Profiles and phases", "MEDIUM: weight to lose", "%", 30, 70, 1, 0, 52),
    ("loss_dry", "Profiles and phases", "DRY: weight to lose", "%", 30, 70, 1, 0, 62),
    ("d1_hours", "Profiles and phases", "Drying 1 lasts", "h", 1, 48, 0.5, 1, 12),
    ("d2_goal", "Profiles and phases", "Drying 2 ends at", "% of target", 50, 95, 1, 0, 80),
    ("kp", "Heater PI loop", "Kp: heat per C below aim", "%/°C", 1, 100, 0.5, 1, 20),
    ("ti", "Heater PI loop", "Ti: integral time", "min", 1, 120, 0.5, 1, 15),
    ("top_min", "Heater time limits", "Above 80 % for at most", "min", 1, 20, 1, 0, 10),
    ("high_min", "Heater time limits", "Above 60 % for at most", "min", 5, 60, 1, 0, 30),
    ("fan_step", "Fan controller", "Smallest step", "%", 1, 10, 1, 0, 2),
    ("fan_stepmax", "Fan controller", "Biggest step", "%", 2, 30, 1, 0, 16),
    ("fan_period", "Fan controller", "Decides every", "s", 30, 600, 10, 0, 120),
]
values = {s[0]: s[8] for s in SETTINGS}
box = {"mode": "AUTO", "heater": 46, "fan": 34, "door_on": True}
fw = {"version": "1.2.0", "tag": "", "started": 0.0, "error": ""}   # a pretend firmware update


def update_state():
    """Act out an update: 8 s downloading, 3 s installed, then the new version, on trial for 20 s."""
    if not fw["tag"]:
        return "failed" if fw["error"] else "idle", 0, False
    t = time.time() - fw["started"]
    if t < 8:
        return "downloading", int(t / 8 * 100), False
    if t < 11:
        return "installed - restarting", 100, False
    fw["version"] = fw["tag"][1:]
    if t < 31:
        return "on trial", 0, True
    fw["tag"] = ""
    return "idle", 0, False


def check(key, v):
    """Like Settings::check() on the box. None = allowed."""
    s = next(x for x in SETTINGS if x[0] == key)
    if not (s[4] - 0.001 <= v <= s[5] + 0.001):
        return "out of range"
    for p in ("d1", "d2", "fi"):
        if key == p + "_rhlo" and v > values[p + "_rhhi"] - 5:
            return "must be at least 5 below the high end of the band"
        if key == p + "_rhhi" and v < values[p + "_rhlo"] + 5:
            return "must be at least 5 above the low end of the band"
    if key == "fan_step" and v > values["fan_stepmax"]:
        return "can't be bigger than the biggest step"
    if key == "fan_stepmax" and v < values["fan_step"]:
        return "can't be smaller than the smallest step"
    return None


# ---- the made-up batch ----
def loss_at(h):
    """A made-up drying curve: fast at first, slowing down."""
    return 68 * (1 - math.exp(-h / 70))


def phase_at(h):
    if h < 6:
        return "DRYING 1"
    if 21 < h < 21.3:
        return "PAUSED"
    return "DRYING 2" if h < 48 else "FINISHING"


def fake_log():
    """The batch log so far: 40 h, plus a row (5 min) for every 10 s the mock has run."""
    random.seed(1)
    end_h = 40 + int((time.time() - STARTED) / 10) * 5 / 60
    rows = ["batch_s,phase,temp_c,rh_pct,weight_g,fan_pct,heater_pct,loss_pct,integrity_pt,note"]
    h = 0.0
    while h <= end_h + 1e-6:
        ph = phase_at(h)
        aim = 23 if ph == "DRYING 1" else 27.5
        t = aim - 1.5 * math.exp(-h / 1.5) + random.uniform(-0.3, 0.3)
        rh = 58 - 10 * (1 - math.exp(-h / 10)) + random.uniform(-2, 2)
        loss = loss_at(h) + random.uniform(-0.15, 0.15)
        heat = 0 if ph == "PAUSED" else max(0, min(100, 45 + random.uniform(-15, 15)))
        fan = 20 if ph == "PAUSED" else 25 + (8 if rh > 52 else 0)
        note = {0.0: "start", 6.0: "change", 21.0833: "pause", 21.3333: "resume"}.get(round(h, 4), "")
        if 30 < h < 31:
            note = (note + " RH_HIGH").strip()
        rows.append(f"{int(h * 3600)},{ph},{t:.2f},{rh:.1f},{START_G * (1 - loss / 100):.1f},"
                    f"{fan:.0f},{heat:.0f},{loss:.2f},0.6,{note}")
        h += 5 / 60
    return ("\n".join(rows) + "\n").encode("utf-8")


def recipe():
    return [{"phase": n, "tempC": values[p + "_aim"], "rhLow": values[p + "_rhlo"], "rhHigh": values[p + "_rhhi"],
             "fanMin": values[p + "_fanmin"], "fanMax": 100}
            for n, p in (("DRYING 1", "d1"), ("DRYING 2", "d2"), ("FINISHING", "fi"))]


def now_state():
    h = 40 + (time.time() - STARTED) / 3600
    loss = loss_at(h)
    applied = box["heater"]
    return {
        "version": fw["version"], "time": int(time.time()), "phase": "DRYING 2", "dryingPhase": "DRYING 2", "profile": "MEDIUM",
        "targetPct": values["loss_med"], "batchNo": 3, "batchHours": round(h, 2), "speed": 1, "mode": box["mode"],
        "fault": 0, "faultText": "", "tempC": round(27.4 + random.uniform(-0.2, 0.2), 2),
        "rh": round(53 + random.uniform(-1, 1), 1), "aimC": values["d2_aim"],
        "rhLow": values["d2_rhlo"], "rhHigh": values["d2_rhhi"],
        "heaterPct": applied, "heaterLimit": 100, "heaterBlocked": False, "heaterBlock": None,
        "fanPct": box["fan"], "fanRpm": 600 + box["fan"] * 34, "startG": START_G,
        "nowG": round(START_G * (1 - loss / 100), 1), "lossPct": round(loss, 2), "integrityPts": 0.6,
        "grade": "G", "byWeight": True, "door": "SHUT" if box["door_on"] else "shut (ignored)",
        "uptimeS": int(time.time() - STARTED) + 151200, "rssi": -63,
        "warnings": [{"name": "RH_HIGH", "text": "fan at its maximum, humidity still above the band (damp room air?)"}],
        "drying1Hours": values["d1_hours"], "drying2GoalPct": values["d2_goal"], "recipe": recipe(),
    }


def tech_state():
    n = now_state()
    upd, pct, trial = update_state()
    return {
        "cloud": "connected", "cloudError": "", "cloudSent": 1234, "cloudGot": 56, "cloudWatched": True,
        "pinSet": True, "otaRepo": "M-Attwood/Biltong-Box", "update": upd, "updateError": fw["error"],
        "updatePct": pct, "updateCode": 0, "updateTrial": trial, "updateTag": fw["tag"],
        "version": fw["version"], "built": "Nov 23 2026 10:12:41", "chip": "ESP32-D0WD-V3", "chipRev": 3, "cpuMHz": 240,
        "flashMB": 16, "psramKB": 2048, "heapKB": 171, "heapMinKB": 142, "uptimeS": n["uptimeS"],
        "restart": "power on", "mode": box["mode"], "ip": "192.168.1.57", "rssi": -63, "channel": 6,
        "fsUsedKB": 412, "fsTotalKB": 9984, "batchNo": 3,
        "sensor": "OK", "tempC": n["tempC"], "rh": n["rh"], "avgTempC": 27.38, "aimC": n["aimC"],
        "piError": 0.12, "piP": 2.4, "piI": 43.6, "piOut": 46.0, "piCeiling": 100, "piKp": values["kp"],
        "piTiS": values["ti"] * 60,
        "heaterAsked": box["heater"], "heaterEffective": box["heater"], "heaterApplied": box["heater"],
        "heaterLimit": 100, "heaterPinOn": random.random() < box["heater"] / 100, "heaterBlock": None,
        "topUsedS": 0, "topMaxS": values["top_min"] * 60, "topHeld": False,
        "highUsedS": 120, "highMaxS": values["high_min"] * 60, "highHeld": False,
        "fanPct": box["fan"], "fanRpm": n["fanRpm"], "fanRawRpm": n["fanRpm"] + 12, "fanStalled": False,
        "fanMin": values["d2_fanmin"], "fanMax": 100, "rhLow": n["rhLow"], "rhHigh": n["rhHigh"],
        "avgRh": 52.8, "rhTrend": 0.6, "fanUpStep": 4, "fanDownStep": int(values["fan_step"]),
        "dryCapOn": False, "dryCapPct": 100, "fanDecision": "too damp and still climbing: up faster",
        "scaleStatus": "OK", "scaleCalibrated": True, "scaleRaw": 154210, "scaleZero": -96512,
        "gramsPerCount": 0.010042, "nowG": n["nowG"], "startG": START_G, "startTempC": 23.4,
        "lossPct": n["lossPct"], "integrityPts": 0.6, "grade": "G", "byWeight": True,
        "phase": "DRYING 2", "dryingPhase": "DRYING 2", "profile": "MEDIUM", "targetPct": values["loss_med"],
        "batchHours": n["batchHours"], "phaseHours": n["batchHours"] - 12, "speed": 1,
        "startStep": "-", "startPrompt": "", "stillBlocks": 0, "stillSpread": None, "stillWaitS": 0,
        "doorSwitchOn": box["door_on"], "doorShut": True, "fault": 0, "warnings": ["RH_HIGH"],
        "phoneOn": True, "phoneSent": 7, "phoneFailed": 0, "phoneDropped": 0, "phoneWaiting": 0, "phoneLast": 200,
    }


def settings_list():
    return [{"key": k, "group": g, "label": l, "unit": u, "min": lo, "max": hi, "step": st, "dp": dp,
             "value": values[k], "def": d} for k, g, l, u, lo, hi, st, dp, d in SETTINGS]


class Box(BaseHTTPRequestHandler):
    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/":
            self.reply(200, "text/html; charset=utf-8", raw_string("web_page.h", "HTML"))
        elif url.path == "/hood":
            self.reply(200, "text/html; charset=utf-8", raw_string("web_hood.h", "HTML"))
        elif url.path == "/droog.css":
            self.reply(200, "text/css; charset=utf-8", raw_string("web_css.h", "CSS"))
        elif url.path == "/api/now":
            self.json(200, now_state())
        elif url.path == "/api/tech":
            self.json(200, tech_state())
        elif url.path == "/api/settings":
            self.json(200, settings_list())
        elif url.path == "/api/files":
            self.json(200, [{"name": f"batch_{n:04d}.csv", "size": s} for n, s in ((1, 210000), (2, 288000), (3, 61000))])
        elif url.path == "/log":
            q = parse_qs(url.query)
            name, start = q.get("file", [""])[0], int(q.get("from", ["0"])[0] or 0)
            self.reply(200, "text/csv", fake_log()[start:] if name else b"")
        else:
            self.reply(404, "text/plain", b"Not here. Try /")

    def do_POST(self):
        url = urlparse(self.path)
        length = int(self.headers.get("Content-Length") or 0)
        form = {k: v[0] for k, v in parse_qs(self.rfile.read(length).decode("utf-8")).items()}
        try:
            value = float(form["value"]) if "value" in form else None
        except ValueError:
            return self.json(400, {"ok": False, "error": "not a number"})

        if url.path == "/api/control":
            cmd = form.get("cmd")
            if cmd in ("auto", "manual"):
                box["mode"] = cmd.upper()
            elif cmd in ("heater", "fan"):
                if value is None or not 0 <= value <= 100:
                    return self.json(400, {"ok": False, "error": "value must be 0 to 100"})
                box["mode"], box[cmd] = "MANUAL", int(value)
            elif cmd == "door":
                box["door_on"] = bool(value)
            else:
                return self.json(400, {"ok": False, "error": "unknown command"})
            return self.json(200, {"ok": True})
        if url.path == "/api/set":
            key = form.get("key")
            if key not in values:
                return self.json(400, {"ok": False, "error": "no such setting"})
            if value is None:
                return self.json(400, {"ok": False, "error": "not a number"})
            why = check(key, value)
            if why:
                return self.json(400, {"ok": False, "error": why})
            values[key] = value
            return self.json(200, {"ok": True})
        if url.path == "/api/settings/reset":
            values.update({s[0]: s[8] for s in SETTINGS})
            return self.json(200, {"ok": True})
        if url.path == "/api/ota":
            tag = form.get("tag", "")
            if not re.fullmatch(r"v\d[\d.]{0,10}", tag):
                return self.json(400, {"ok": False, "error": "not a release name (like v1.2.1)"})
            if tag == "v" + fw["version"]:
                return self.json(409, {"ok": False, "error": "the box is already running that version"})
            if update_state()[0] != "idle":
                return self.json(409, {"ok": False, "error": "an update is already under way"})
            fw.update(tag=tag, started=time.time(), error="")
            return self.json(200, {"ok": True})
        self.reply(404, "text/plain", b"Not here")

    def json(self, code, obj):
        self.reply(code, "application/json", json.dumps(obj).encode("utf-8"))

    def reply(self, code, kind, body):
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def log_message(self, *args):   # keep the terminal quiet
        pass


if __name__ == "__main__":
    port = int(sys.argv[1]) if len(sys.argv) > 1 else 8765
    print(f"Pretend box at http://localhost:{port}  (Ctrl+C to stop)")
    ThreadingHTTPServer(("127.0.0.1", port), Box).serve_forever()
