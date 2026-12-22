"""Summarize QPC intervals in the muted --pace diagnostic only."""
from pathlib import Path
import re, statistics, sys, math

fields="outside scan trilog batch idle release texalloc capture depthinit setup fence".split()
data=(Path(sys.argv[1])/"native.err").read_text(errors="replace")
flips=[int(f) for f in re.findall(r"\[forest\] sample=\d+ flip=(\d+)",data)][:180]
if len(flips)!=180 or flips!=list(range(flips[0],flips[0]+180)):
    raise ValueError("Nonconsecutive forest flips")
rows=[]
for line in data.splitlines():
    if not line.startswith("[host] "): continue
    d={k:float(v) for k,v in re.findall(r"(\w+)=([\d.]+)",line)}
    d["ms"]=sum(d[k] for k in fields)
    rows.append(d)
if [d["frame"] for d in rows[:179]]!=list(range(2,181)) or len({d["tid"] for d in rows[:179]})!=1:
    raise ValueError("Expected consecutive frames 2-180 from one thread")
def show(d):
    print(" ".join(f"{k}={d[k]:.2f}" for k in ["frame","ms",*fields] if d[k]>.01))
show(rows[0])
for first,last in [(3,48),(50,180)]:
    window=rows[first-2:last-1]
    ms=sorted(d["ms"] for d in window)
    print(first,last,"FPS %.2f median %.2f p95 %.2f max %.2f late %d/%d" % (
        1000/statistics.mean(ms),statistics.median(ms),ms[math.ceil(.95*len(ms))-1],max(ms),
        sum(t>1000/30 for t in ms),len(ms)))
    print("stage means")
    show({k:statistics.mean(d[k] for d in window) for k in ["frame","ms",*fields]})
    for d in sorted(window,key=lambda d:-d["ms"])[:3]: show(d)
