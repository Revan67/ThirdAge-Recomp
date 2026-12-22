"""Summarize framebuffer latch intervals between numbered tutorial screenshots."""
from pathlib import Path
import statistics as st,struct,sys,re,math
p=Path(sys.argv[1])
shots={int(i):int(t) for i,t in re.findall(r'\[shot\] (\d+) (\d+)',(p/'native.err').read_text(errors='ignore'))}
hz,*t=[i[0] for i in struct.iter_unpack('<q',(p/'presents.bin').read_bytes())]
if hz<=0 or any(v<=u for u,v in zip(t,t[1:])): raise ValueError('Invalid presentation sequence')
for arg in sys.argv[2:]:
 a,b=map(int,arg.split('-'))
 if not t[0]<=shots[a]<shots[b]<=t[-1]: raise ValueError('Incomplete window')
 x=[i for i in t if shots[a]<=i<=shots[b]]
 d=[1000*(v-u)/hz for u,v in zip(x,x[1:])]
 if not d: print(arg,'no intervals');continue
 print(arg,len(x),'fps %.2f med %.2f p95 %.2f worst %.2f late %d/%d'%(1000/st.mean(d),st.median(d),sorted(d)[math.ceil(.95*len(d))-1],max(d),sum(v>1000/30 for v in d),len(d)))
