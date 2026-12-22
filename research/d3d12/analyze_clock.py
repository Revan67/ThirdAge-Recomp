"""Usage: analyze_clock.py capture_dir start-end [...] (native shot IDs or xemu seconds)."""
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
for arg in sys.argv[2:]:
 a,b=map(int,arg.split('-'))
 rows=[r for r in allrows if s[a]<=r[0]<=s[b]]
 if len(rows)<2: raise SystemExit("Insufficient samples: "+arg)
 dt=(rows[-1][0]-rows[0][0])/hz
 n=len(rows)-1
 if metrics.exists() and rows[0][0] in timings and rows[-1][0] in timings:
  before,after=timings[rows[0][0]],timings[rows[-1][0]]
  print('submits, stage/fence/unpack'+('/outside' if v2 else '')+' ms per flip',*[round((v-u)/n*(1000/hz if i else 1),3)
             for i,(u,v) in enumerate(zip(before,after))])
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
