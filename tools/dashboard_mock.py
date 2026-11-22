"""dashboard_mock.py - try the dashboard page on a PC, without the box.

It pretends to be the box: it serves the page straight out of
include/web_page.h, plus made-up answers for /api/now, /api/files and /log
(a 40-hour batch, 1 row every 5 minutes). Use it to see page changes before
uploading.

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
PAGE_H = HERE.parent / "include" / "web_page.h"
START_G, TARGET = 2480.0, 52
STARTED = time.time()


def page():
    """The HTML between R"HTML( and )HTML" in web_page.h (read fresh each time)."""
    text = PAGE_H.read_text(encoding="utf-8")
    return re.search(r'R"HTML\((.*)\)HTML"', text, re.S).group(1).encode("utf-8")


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
    random.seed(1)
    rows = ["batch_s,phase,temp_c,rh_pct,weight_g,fan_pct,heater_pct,loss_pct,integrity_pt,note"]
    h = 0.0
    while h <= 40:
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


def now_json():
    h = 40 + (time.time() - STARTED) / 3600
    loss = loss_at(h)
    return json.dumps({
        "phase": "DRYING 2", "dryingPhase": "DRYING 2", "profile": "MEDIUM", "targetPct": TARGET,
        "batchNo": 3, "batchHours": round(h, 2), "speed": 1, "mode": "AUTO",
        "fault": 0, "faultText": "", "tempC": round(27.4 + random.uniform(-0.2, 0.2), 2),
        "rh": round(47 + random.uniform(-1, 1), 1), "aimC": 27.5, "rhLow": 40, "rhHigh": 50,
        "heaterPct": 46, "heaterLimit": 100, "heaterBlocked": False, "heaterBlock": None,
        "fanPct": 25, "fanRpm": 1240, "startG": START_G, "nowG": round(START_G * (1 - loss / 100), 1),
        "lossPct": round(loss, 2), "integrityPts": 0.6, "grade": "G", "byWeight": True,
        "door": "shut", "uptimeS": int(time.time() - STARTED) + 151200, "rssi": -63,
        "warnings": [{"name": "TEMP_LOW", "text": "heater at its limit, air still over 1 C below the aim (cold room?)"}],
        "drying1Hours": 12, "drying2GoalPct": 80,
        "recipe": [
            {"phase": "DRYING 1", "tempC": 23.0, "rhLow": 50, "rhHigh": 60, "fanMin": 20, "fanMax": 60},
            {"phase": "DRYING 2", "tempC": 27.5, "rhLow": 40, "rhHigh": 50, "fanMin": 20, "fanMax": 50},
            {"phase": "FINISHING", "tempC": 25.0, "rhLow": 45, "rhHigh": 55, "fanMin": 20, "fanMax": 40},
        ],
    }).encode("utf-8")


class Box(BaseHTTPRequestHandler):
    def do_GET(self):
        url = urlparse(self.path)
        if url.path == "/":
            self.reply(200, "text/html; charset=utf-8", page())
        elif url.path == "/api/now":
            self.reply(200, "application/json", now_json())
        elif url.path == "/api/files":
            files = [{"name": f"batch_{n:04d}.csv", "size": s} for n, s in ((1, 210000), (2, 288000), (3, 61000))]
            self.reply(200, "application/json", json.dumps(files).encode())
        elif url.path == "/log":
            name = parse_qs(url.query).get("file", [""])[0]
            self.reply(200, "text/csv", fake_log() if name else b"")
        else:
            self.reply(404, "text/plain", b"Not here. Try /")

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
