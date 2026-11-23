"""Fetch the newest tuning-test log from the box over USB, into a CSV file.

Run it with PlatformIO's own Python, which already has the serial library:
    & "$env:USERPROFILE\\.platformio\\penv\\Scripts\\python.exe" tools\\fetch_log.py
    ... --port COM5           if the board isn't on COM4
    ... --out D:\\somewhere    to save somewhere else (default: ..\\test_logs next to firmware\\)

Close the Serial Monitor first: only one program can use the port at a time.
It sends 'g' and saves what the box prints between its start and end markers:
    --- /test_0003.csv ---
    ...the CSV...
    --- end ---
"""

import argparse
import os
import sys
import time

try:
    import serial   # "pyserial": in PlatformIO's Python, or: python -m pip install pyserial
except ImportError:
    sys.exit("No serial library here. Run this with PlatformIO's Python (see the top of this file).")

HERE = os.path.dirname(os.path.abspath(__file__))
DEFAULT_OUT = os.path.normpath(os.path.join(HERE, "..", "..", "test_logs"))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", default="COM4", help="the board's serial port (default COM4)")
    ap.add_argument("--out", default=DEFAULT_OUT, help=f"folder to save into (default {DEFAULT_OUT})")
    ap.add_argument("--wait", type=float, default=5.0,
                    help="seconds to let the board start up first (opening the port can reset it)")
    a = ap.parse_args()

    port = serial.Serial()
    port.port = a.port
    port.baudrate = 115200
    port.timeout = 1.0
    port.dtr = False    # don't pull the reset / boot lines while opening
    port.rts = False
    try:
        port.open()
    except serial.SerialException as e:
        sys.exit(f"Can't open {a.port}: {e}\n(Is the Serial Monitor still open? Is it the right COM port?)")

    print(f"Opened {a.port}. Waiting {a.wait:.0f} s in case the board restarted...")
    time.sleep(a.wait)
    port.reset_input_buffer()       # throw away start-up chatter
    port.write(b"g")

    name, rows, started, ended = None, [], False, False
    last_data = time.time()
    while time.time() - last_data < 15:          # give up after 15 s of silence
        raw = port.readline()
        if not raw:
            continue
        last_data = time.time()
        line = raw.decode("utf-8", errors="replace").rstrip("\r\n")
        if not started:
            if line.startswith("--- /test_") and line.endswith(" ---"):
                name = line[5:-4].lstrip("/")    # "test_0003.csv"
                started = True
                print(f"Receiving {name} ...")
            elif line.startswith("Test log:"):    # e.g. "Test log: not while a test or batch is running"
                port.close()
                sys.exit(f"The box says: {line}")
            continue
        if line == "--- end ---":
            ended = True
            break
        rows.append(line)
        if len(rows) % 500 == 0:
            print(f"  {len(rows)} lines")
    port.close()

    if not started:
        sys.exit("Nothing came back. Is the firmware running? Try a longer --wait.")
    if not ended:
        print("WARNING: the log stopped before its end marker - saving what arrived; try again for the rest.")

    os.makedirs(a.out, exist_ok=True)
    path = os.path.join(a.out, name)
    with open(path, "w", newline="\n", encoding="utf-8") as f:
        f.write("\n".join(rows) + "\n")
    print(f"Saved {len(rows)} lines to {path}")
    print(f'Next:  python "{os.path.join(HERE, "analyse_test.py")}" "{path}"')


if __name__ == "__main__":
    main()
