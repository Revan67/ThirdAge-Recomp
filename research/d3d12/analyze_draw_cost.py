"""Rank recurring D3D12 group shapes within one shot interval."""
import argparse
from collections import defaultdict
from pathlib import Path
import statistics
import struct

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("capture", type=Path)
parser.add_argument("start", type=int)
parser.add_argument("end", type=int)
args = parser.parse_args()
groups = defaultdict(list)
shots = {}
with (args.capture / "native.err").open(errors="replace") as f:
    for line in f:
        if line.startswith("[shot] "):
            _, i, tick = line.split()
            shots[int(i)] = int(tick)
        if line.startswith("[draw-cost] "):
            row = line.split()[1:]
            groups[int(row[0])].append(tuple(map(int, row[1:11])) + tuple(map(float, row[11:])))

with (args.capture / "frameclock.bin").open("rb") as f:
    f.read(8)
    frames = []
    while len(buf := f.read(4136)) == 4136:
        tick, flip = struct.unpack_from("<qI", buf)
        if shots[args.start] <= tick < shots[args.end]:
            frames.append(flip)
if not frames or not any(groups[i] for i in frames):
    parser.error("No timed groups in interval")
rows = defaultdict(list)
if any(i not in groups for i in frames):
    parser.error("Missing draw samples in interval")
for i in frames:
    for row in groups[i]:
        order, flags, shape, materials, batches, calls, *costs = row
        rows[flags, shape, materials].append((i, *row))
print("frames", len(frames), "groups", sum(map(len, rows.values())))
print("flags texture materials | samples draw_ms/frame median_us max_us | avg batches calls program crossing inside other | peak flip ordinal")
for (flags, shape, materials), samples in sorted(rows.items(), key=lambda p: -sum(x[-2] for x in p[1]))[:14]:
    us = [r[-2] for r in samples]
    print(flags, divmod(shape, 10000), materials, "|", len(us), round(sum(us)/len(frames)/1000,3),
          round(statistics.median(us),1), max(us), "|",
          *(round(statistics.mean(col)) for col in list(zip(*samples))[5:11]),
          "|", *samples[us.index(max(us))][:2])

all_rows = [x for samples in rows.values() for x in samples]
releases = [x for x in all_rows if x[2] & 8]
if releases:
    print("async per flip, calls and draw ms",
          round(sum(x[6] for x in releases)/len(frames), 2),
          round(sum(x[-2] for x in releases)/len(frames)/1000, 3))
for name, subset in (
    ("128-square two materials", [x for x in releases if x[3:5] == (1280128, 2)]),
    ("256-square nine or more materials", [x for x in releases if x[3] == 2560256 and x[4] >= 9]),
):
    if subset:
        print(name, "samples, calls/group, draw ms/flip, median and p95 us/group",
              len(subset), round(statistics.mean(x[6] for x in subset), 2),
              round(sum(x[-2] for x in subset)/len(frames)/1000, 3),
              round(statistics.median(x[-2] for x in subset), 2),
              sorted(x[-2] for x in subset)[(95*len(subset)-1)//100])
print("top draw times by flip ordinal flags shape materials batches calls program crossing inside other upload_us draw_us readback_us")
for x in sorted(all_rows, key=lambda r: -r[-2])[:5]:
    print(*x)
