"""Usage: analyze_clock.py capture_dir start-end [...] (native shot IDs, fSTART-END flip boundaries, or xemu seconds)."""
from pathlib import Path
import sys, statistics as st, re, struct, collections
if len(sys.argv)<3:
    raise SystemExit(__doc__)
p=Path(sys.argv[1])
if (p/'clock.txt').exists():
    data=[line.split() for line in (Path(sys.argv[1])/'clock.txt').read_text().splitlines()]
    def fl(x):return struct.unpack('<f',struct.pack('<I',x))[0]
    for arg in sys.argv[2:]:
     a,b=map(int,arg.split('-'))
     rows=[(float(t),*[int(k,16) for k in v]) for t,*v in data if a<=float(t)<=b]
     if len(rows)<2: raise SystemExit("Insufficient samples: "+arg)
     dt=rows[-1][0]-rows[0][0]
     diffs=[(v[1]-u[1],fl(v[2])) for u,v in zip(rows,rows[1:]) if v[1]!=u[1]]
     print(arg,len(rows),round((rows[-1][4]-rows[0][4])/dt,2),round((rows[-1][1]-rows[0][1])/dt,2),len(diffs),round(sum(x for k,x in diffs)/dt,3),collections.Counter(round(x,4) for k,x in diffs).most_common(6),sum(r[3]!=0 for r in rows))
     if (p/'flip.log').exists() and (p/'markers').exists():
      markers=[line.split() for line in (p/'markers').read_text().splitlines()
               if line and line[0].isdigit() and a<=float(line.split()[0])<=b
               and line.split()[-1].isdigit()]
      if len(markers)>1:
       start,end=markers[0],markers[-1]
       part=(p/'flip.log').read_bytes()[int(start[-1]):int(end[-1])]
       print('NV2A flip writes/s',round(part.count(b'nv2a_pgraph_flip_increment_write')/(float(end[0])-float(start[0])),3))
    sys.exit(0)
s={int(i):int(t) for i,t in re.findall(r'\[shot\] (\d+) (\d+)',(p/'native.err').read_text(errors='ignore'))}
log=(p/'native.err').read_text(errors='ignore').splitlines()
gaps=[tuple(map(int,m.groups())) for line in log if (m:=re.match(
    r'\[poll-gap\] qpc=(\d+) ticks=(\d+) longest=(\d+) empty=(\d+)',line))]
screens=[list(map(int,re.findall(r'=(\d+)',line))) for line in log if line.startswith('[screen-check]')]
checks=[list(map(int,re.findall(r'=(\d+)',line))) for line in log if line.startswith('[battle-check]')]
data=(p/'frameclock.bin').read_bytes()
hz=struct.unpack_from('<q',data)[0]
fmt=struct.Struct('<qII fII fII')
size=fmt.size+256*16
allrows=[(*fmt.unpack_from(data,i),i+40) for i in range(8,len(data)-size+1,size)]
print('total',len(allrows),'shots',max(s))
metrics=p/'transfers-v2.bin'
v2=metrics.exists()
if not v2: metrics=p/'transfers.bin'
if metrics.exists():
 samples=metrics.read_bytes()
 records=struct.Struct('<6Q' if v2 else '<5Q')
 timings={t:counts for t,*counts in
          records.iter_unpack(samples[:len(samples)//records.size*records.size])}
geo={}
if (p/'geometry.csv').exists():
 lines=(p/'geometry.csv').read_text().splitlines(keepends=True)
 for line in lines[1:]:
  if not line.endswith("\n"): continue  # incomplete final record during capture
  flip,*values=map(int,line.split(','))
  if len(values) not in (11,16) or flip in geo: raise ValueError("Invalid geometry row")
  geo[flip]=values
for arg in sys.argv[2:]:
 a,b=map(int,arg.removeprefix('f').split('-'))
 rows=([r for r in allrows if a<=r[1]<=b] if arg.startswith('f') else
       [r for r in allrows if s[a]<=r[0]<=s[b]])
 if len(rows)<2: raise SystemExit("Insufficient samples: "+arg)
 dt=(rows[-1][0]-rows[0][0])/hz
 n=len(rows)-1
 elapsed=[1000*(v[0]-u[0])/hz for u,v in zip(rows,rows[1:])]
 streak=longest=0
 for ms in elapsed:
  streak=streak+1 if ms>1000/30 else 0
  longest=max(longest,streak)
 print(arg,'longest late streak, peak ms, over 35 ms',longest,round(max(elapsed),3),sum(ms>35 for ms in elapsed))
 intervals=sorted(elapsed)
 print(arg,'p95 ms, late/total',round(intervals[(95*n-1)//100],2),sum(x>1000/30 for x in intervals),n)
 if geo:
  group=[geo[r[1]] for r in rows[1:] if r[1] in geo]
  if len(group)!=n: print("Incomplete geometry coverage",len(group),n)
  else:
   costs=[sum(v)/n for v in zip(*group)]
   materials = [list(map(int,line.split()[1:])) for line in log if line.startswith("[material] ")]
   if materials:
    frame_ids = {r[1] for r in rows[1:]}
    m = [r for r in materials if r[0] in frame_ids]
    print("texture comparisons/identical MB/estimated ms per flip",
          round(sum(r[1] for r in m)/n,1), round(sum(r[2] for r in m)/n/1e6,2),
          round(sum(r[3] for r in m)*31000/n/hz,3))
   print("ms other/setup/collect/program/fixed/flush",*[round(v*1000/hz,3) for v in costs[:6]])
   print("batches/groups/tris/programTris/prepared",*[round(v,1) for v in costs[6:11]])
   if len(costs)==16:
    print("fixedProjective/uniqueIndices/degenerate/allClipCalls/clippedAway",*[round(v,1) for v in costs[11:]])
    if costs[11]: print("within-batch repeated index %",round(100*(1-costs[12]/(3*costs[11])),2))
   print("stage total minus wall ms/flip",round(sum(costs[:6])*1000/hz-1000*dt/n,4))
 if gaps:
  samples=[g for g in gaps if rows[0][0]<g[0]<=rows[-1][0]]
  print('poll gaps >20ms',len(samples))
  for t,ticks,longest,empty in sorted(samples,key=lambda g:-g[1])[:3]:
   flip=next(r[1] for r in rows if r[0]>=t)
   print('ending before flip',flip,'gap ms, longest poll ms, empty polls',
         round(ticks*1000/hz,3),round(longest*1000/hz,3),empty)
 if metrics.exists() and rows[0][0] in timings and rows[-1][0] in timings:
  before,after=timings[rows[0][0]],timings[rows[-1][0]]
  print('submits, stage/fence/unpack'+('/outside' if v2 else '')+' ms per flip',*[round((v-u)/n*(1000/hz if i else 1),3)
             for i,(u,v) in enumerate(zip(before,after))])
  if v2 and all(r[0] in timings for r in rows):
   heavy=[]
   fence_spikes=[]
   heavy_geo=[]
   import bisect
   latch=p/"presents.bin"
   ts=[]
   if latch.exists():
    stream=latch.read_bytes()
    if len(stream)>=8 and struct.unpack_from("<q",stream)[0]==hz:
     ts=[t for t, in struct.iter_unpack("<q",stream[8:len(stream)//8*8])]

   for u,v in zip(rows,rows[1:]):
    costs=[b-a for a,b in zip(timings[u[0]],timings[v[0]])]
    if costs[2]>hz*.05:
     fence_spikes.append(round((u[0]-rows[0][0])/hz,3))
    if costs[4]>hz*.05:
     print("long scan gap total flip/outside ms/vblanks/step",v[1],round(costs[4]*1000/hz,3),v[5]-u[5],round(v[3],4),
           "latch offsets ms", [round((t-u[0])*1000/hz,2) for t in ts[bisect.bisect_left(ts,u[0]):bisect.bisect_left(ts,v[0])]][:6] if ts else "unavailable")
    if costs[0]>=28:
     if v[1] in geo: heavy_geo.append(geo[v[1]])
     heavy.append([(v[0]-u[0])*1000/hz,costs[0],*(t*1000/hz for t in costs[1:4])])
   if fence_spikes:
    print("summed fence >50 ms, count and first 24 interval starts (seconds)",len(fence_spikes),fence_spikes[:24])
   if heavy_geo and len(heavy_geo)==len(heavy):
    print("heavy other/setup/collect/program/fixed/flush ms and batches",
          *(round(st.mean(c)*(1000/hz if i<6 else 1),3) for i,c in enumerate(zip(*heavy_geo)) if i<=6))
   if heavy:
    print(">=28 submits, count, mean ms/groups/stage/wait/unpack, wait p95, late",len(heavy),
          *(round(st.mean(col),3) for col in zip(*heavy)),
          round(sorted(h[3] for h in heavy)[(95*len(heavy)-1)//100],3),
          sum(h[0]>1000/30 for h in heavy))
  worst=max(zip(rows,rows[1:]),key=lambda pair:pair[1][0]-pair[0][0])
  pre,post=(timings[r[0]] for r in worst)
  print('worst flip',worst[1][1],round((worst[1][0]-worst[0][0])*1000/hz,3),
        'ms, submits and same costs',*[round((v-u)*(1000/hz if i else 1),3)
        for i,(u,v) in enumerate(zip(pre,post))])
 diff=[v[3] for u,v in zip(rows,rows[1:]) if u[2]!=v[2]]
 print(arg,n,'fps/VB/prev/guest/acc',*[round(x/dt,3) for x in [n,rows[-1][5]-rows[0][5],rows[-1][2]-rows[0][2],sum(diff),rows[-1][7]-rows[0][7]]], 'reset',sum(bool(r[4]) for r in rows),'delta',collections.Counter(round(x,4) for x in diff).most_common(4))
 bins=collections.Counter()
 for r in rows[1:]:
  for k,(ticks,tris,large) in enumerate(struct.iter_unpack('<qII',data[r[-1]:r[-1]+4096])):
   if ticks:bins[k]+=ticks
 print('ms sw/total',round(sum(bins.values())*1000/hz/n,2),round(1000*dt/n,2),'groups',round(st.mean(r[8] for r in rows),2),[(hex(k),round(v*1000/hz/n,2)) for k,v in bins.most_common(6)])
 for k,v in bins.most_common(5):
  tr=[struct.unpack_from('<qII',data,r[-1]+16*k) for r in rows[1:]]
  print(hex(k),round(sum(t[1] for t in tr)/n,1),round(sum(t[2] for t in tr)/n,1))
 for mode in (3,4,5):
  passes=[c for c in screens if len(c)==6 and rows[0][1]<=c[0]<rows[-1][1] and c[1]==mode]
  if passes:
   print('screen mode',mode,'groups',len(passes),'changed/beyond2/peak',
         sum(c[3] for c in passes),sum(c[4] for c in passes),max(c[5] for c in passes))
 for kind in (1,2,3,4,5,6,7,8,9):
  sample=[c for c in checks if len(c)==9 and rows[0][1]<=c[0]<rows[-1][1] and c[1]==kind]
  if sample:
   print('kind',kind,'groups',len(sample),'triangles/diff/beyond2/peak/depth/zpeak/stencil',
         *[max(col) if i in (5,7) else sum(col) for i,col in enumerate(zip(*sample)) if i>=2])
