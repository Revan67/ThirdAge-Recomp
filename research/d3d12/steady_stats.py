from pathlib import Path
import sys,re,statistics,math
for folder in sys.argv[1:]:
    log=(Path(folder)/'native.err').read_text(errors='ignore')
    freq,total,blocked=map(int,re.search(r'\[steady\] frequency=(\d+) completed=(\d+) blocked=(\d+)',log).groups())
    rows=[(int(i),int(t)) for i,t in re.findall(r'\[interval\] (\d+) (\d+)',log)]
    if [i for i,_ in rows]!=list(range(2,181)) or min(t for i,t in rows)<=0:
        raise ValueError("Incomplete timing window")
    ms=[1000*t/freq for i,t in rows]
    late=[i for i,t in rows if 30*t>freq]
    print(folder,"blocked",blocked,"of",total)
    print("fps %.2f first %.2f median %.2f p95 %.2f max %.2f late %d/179" %
        (1000/statistics.mean(ms),ms[0],statistics.median(ms),sorted(ms)[math.ceil(len(ms)*.95)-1],max(ms),len(late)))
    print("slowest",sorted(enumerate(ms,2),key=lambda v:-v[1])[:6])
    stages={int(i):(int(a)*1000/freq,int(b)*1000/freq) for i,a,b in re.findall(r'\[cost\] (\d+) (\d+) (\d+)',log)}
    if stages:
        print("frame total outside fence other")
        for i,t in sorted(enumerate(ms,2),key=lambda v:-v[1])[:5]:
            a,b=stages[i]
            print(i,*[round(x,2) for x in [t,a,b,t-a-b]])
        print("average",statistics.mean(ms),*[statistics.mean(x) for x in zip(*stages.values())])
