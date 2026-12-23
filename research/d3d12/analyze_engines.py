"""Join slow fence intervals with host engine counters. Units in milliseconds."""
import sys, re, struct, statistics, collections
from pathlib import Path
root=Path(sys.argv[1])
lines=(root/"engines.tsv").read_text().splitlines()
pid=lines[0]
hz=struct.unpack_from("<Q",(root/"frameclock.bin").read_bytes())[0]
def ms(t):return 1000*t/hz
samples=[]
for line in lines[1:]:
    begin,end=line.split()[:2]
    fields=re.findall(r"pid_[^=]+=\d+",line)
    row={}
    for x in fields:
        key,value=x.split("=")
        _,p,engine=key.split("_",2)
        row[p,engine]=int(value)/10000
    samples.append((int(end),row))
launch=[int(l.split()[0]) for l in (root/"launcher.txt").read_text().splitlines()]
log=(root/"native.err").read_text(errors="replace")
waits=[]
for l in log.splitlines():
    if l.startswith("[wait-qpc]"): _,a,b,ticket=l.split()
    if l.startswith("[sched]"):
        _,flip,split,wait,*times=l.split()
        waits.append((int(a),int(b),int(flip),[float(t)/1000 for t in times]))
print("game",pid,"samples",len(samples),"timed waits",len(waits))
print("start targets gap materials draw readback tail wait cpu-before")
game_engine=collections.Counter()
for _,row in samples:
    for (p,k),v in row.items():
        if p==pid and k.lower().endswith("engtype_3d"):game_engine[k]+=v
engine=game_engine.most_common(1)[0][0]
def summarize(a,b):
    hits=collections.Counter()
    for (x,_),(y,row) in zip(samples,samples[1:]):
        if x<b and y>a:
            for key,t in row.items():
                if key[1]==engine: hits[key]+=t
    return [(p,k.split('_eng_')[-1],round(t,1)) for (p,k),t in hits.most_common(5)]
long=[w for w in waits if ms(w[1]-w[0])>20]
for a,b,f,t in sorted(long,key=lambda w:w[0]-w[1])[:6]:
    print(f,round(ms(b-a),1),"launcher delta",round(ms(a-min(launch,key=lambda x:abs(x-a))),1),
          [round(v,2) for v in t],summarize(a,b))
print("long waits over 20ms",len(long)) if waits else print("No timed group samples. Use flip totals only.")
for cutoff in (5,20,50):
    g=[w for w in waits if ms(w[1]-w[0])>=cutoff]
    if g: print(cutoff,len(g),"medians",*[round(statistics.median(col),3) for col in zip(*(w[3] for w in g))])

print("adapter engine",engine)
counts=collections.Counter()
for a,b,_,_ in long:
    for p,_,t in summarize(a,b):
        if p!=pid and t>=10: counts[p]+=1
print("other PIDs with >=10ms in overlapping counter samples",counts.most_common(5))
if counts:
    other=counts.most_common(1)[0][0]
    bursts=[]
    for t,row in samples:
        if row.get((other,engine),0)<10:continue
        if not bursts or ms(t-bursts[-1][-1])>245:bursts.append([])
        bursts[-1].append(t)
    for group in bursts[:10]:
        print("other busy starts from launch in ms",*[round(ms(t-samples[0][0])) for t in group[:30]])
# Unlike individual scheduled waits, flip aggregates also exist in speed builds.
metrics=(root/"transfers-v2.bin").read_bytes()
rows=list(struct.iter_unpack("<6Q",metrics[:len(metrics)//48*48]))
window=ms(rows[0][0])
spikes=[]
overlap=collections.Counter()
for a,b in zip(rows,rows[1:]):
    if ms(b[3]-a[3])<=50:continue
    spikes.append(round(ms(a[0])-window))
    for p,_,t in summarize(a[0],b[0]):
        if p!=pid and t>=10:overlap[p]+=1
print("flip fence >50ms",len(spikes),spikes[:32],"other busy PIDs",overlap.most_common(4))
