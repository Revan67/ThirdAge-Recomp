"""Measure asynchronous release stages in a completed muted clock capture."""
import argparse
import re
import struct
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("capture", type=Path)
parser.add_argument("windows", nargs="+", help="shot windows such as 43-48 44-45")
args = parser.parse_args()
shots = {}
events = []
with (args.capture / "native.err").open(errors="replace") as log:
    for line in log:
        shot = re.match(r"\[shot\] (\d+) (\d+)", line)
        if shot:
            shots[int(shot[1])] = int(shot[2])
        elif line.startswith("[release-cost] "):
            _, flip, *values = line.split()
            if len(values) != 4:
                parser.error("Incomplete release sample")
            events.append((int(flip), tuple(map(float, values))))

frames = []
with (args.capture / "frameclock.bin").open("rb") as clock:
    clock.read(8)
    while len(row := clock.read(4136)) == 4136:
        frames.append(struct.unpack_from("<qI", row))

print("window frames releases upload_ms draw_ms readback_ms cpu_wait_ms max_wait_us")
for window in args.windows:
    left, right = map(int, window.split("-"))
    if left not in shots or right not in shots:
        parser.error(f"Missing shot in {window}")
    lo, hi = (next((n for t, n in frames if t >= shots[i]), None) for i in (left, right))
    if lo is None or hi is None or hi <= lo:
        parser.error(f"Incomplete clock in {window}")
    costs = [row for n, row in events if lo <= n < hi]
    if not costs:
        parser.error(f"No release samples in {window}")
    print(window, hi-lo, len(costs),
          *(round(sum(column)/(hi-lo)/1000, 3) for column in zip(*costs)),
          max(row[-1] for row in costs))
