"""Correlate the projective queue clock with flip intervals. All columns in us."""
import argparse
from collections import defaultdict
import re
import statistics as st
import struct
from pathlib import Path

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("capture", type=Path)
parser.add_argument("start", type=int)
parser.add_argument("end", type=int)
args = parser.parse_args()
shots = {}
costs = defaultdict(list)
with (args.capture / "native.err").open(errors="ignore") as f:
    for line in f:
        m = re.match(r"\[shot\] (\d+) (\d+)", line)
        if m:
            shots[int(m[1])] = int(m[2])
        if line.startswith("[sched] "):
            _, frame, split, waited, *fields = line.split()
            if len(fields) != 9:
                parser.error("Incomplete timing row")
            costs[int(frame)].append((int(split), int(waited), *map(float, fields)))
with (args.capture / "frameclock.bin").open("rb") as f:
    hz, = struct.unpack("<q", f.read(8))
    frames = []
    while len(row := f.read(4136)) == 4136:
        tick, seq = struct.unpack_from("<qI", row)
        if shots[args.start] <= tick <= shots[args.end]:
            frames.append((tick, seq))
if len(frames)<2 or any(not costs[k] for _, k in frames[1:]):
    parser.error("Incomplete flip coverage")
print("per group us: start targets gap materials draw readback tail wait CPU-before-wait")
def report(label, rows):
    if not rows:
        return
    print(label, len(rows), "blocked", sum(x[1] for x in rows))
    for name, fn in [("mean", st.mean), ("p95", lambda a: sorted(a)[(len(a)*95-1)//100])]:
        print(name, *(round(fn(col),1) for col in list(zip(*rows))[2:]))
    print("negative starts/tails", sum(r[2]<0 for r in rows), sum(r[8]<0 for r in rows))
intervals = [(k,(t-u)*1e6/hz) for (u,_),(t,k) in zip(frames,frames[1:])]
allrows = [row for k,_ in intervals for row in costs[k]]
for split in [0,1]:
    report("split="+str(split), [r for r in allrows if r[0]==split])
for label, rows in [("heavy",[(k,t) for k,t in intervals if len(costs[k])>=28]),
                    ("slowest",sorted(intervals,key=lambda v:-v[1])[:10])]:
    if rows:
        totals = [[sum(col) for col in list(zip(*costs[k]))[2:]] for k,_ in rows]
        print(label,len(rows),"per flip us",*(round(st.mean(c),1) for c in zip(*totals)))
print("largest wait", max(allrows,key=lambda x:x[9]))
