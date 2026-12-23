"""Inspect one local --voice-levels capture. Intervals are native shot IDs."""
import numpy as np, re, sys
from pathlib import Path
p=Path(sys.argv[1])
dtype=np.dtype('i8,u4,u4,u4,u4,u4,u4,f4,(8,)u1,(8,)f4,(32,2)f4')
dtype.names='t frame v base end pos flags ea bin gain x'.split()
assert dtype.itemsize==332
r=np.memmap(p/'levels.bin',mode='r',dtype=dtype,shape=((p/'levels.bin').stat().st_size//332,))
shots=dict((int(i),int(t)) for i,t in re.findall(r'\[shot\] (\d+) (\d+)',(p/'native.err').read_text(errors='ignore')))
def get(a,b):
    if a not in shots or b not in shots or b<=a or shots[b]>r[-1]["t"]:
        raise ValueError(f"Choose a complete sampled interval, got {a}–{b}")
    return r[np.searchsorted(r['t'],shots[a]):np.searchsorted(r['t'],shots[b])]
def analyze(a,b,limit=4):
    z=get(a,b)
    m=z[z['v']==256]
    if not len(m):return
    v=z[z['v']<256]
    assert np.all(m['flags']==1)
    g=np.stack([(v['gain']*((v['bin']&1)==k)).sum(1) for k in range(2)],axis=1)
    x=v['x'].copy()
    mono=v['flags']&1==0
    x[mono,:,1]=x[mono,:,0]
    x*=g[:,None,:]
    energy=(x*x).mean((1,2))
    ids=v['v']
    power=np.bincount(ids,energy,minlength=256)/len(m)
    mix=m['x']
    print('%d-%d active %.1f paused %.1f rms %.3f peak %.2f clip %.2f%%'%(a,b,m['base'].mean(),m['end'].mean(),np.sqrt((mix*mix).mean()),np.abs(mix).max(),100*(np.abs(mix)>1).mean()))
    for i in power.argsort()[::-1][:limit]:
        if power[i]<1e-9:break
        ix=ids==i
        u=v[ix]
        print(' %d %.3f g%.3f/%.3f ea%.3f f%d %x/%x pos%x-%x'%(i,np.sqrt(power[i]),*g[ix].mean(0),u['ea'].mean(),u['flags'][0],u['base'][0],u['end'][0],u['pos'][0],u['pos'][-1]))
if __name__=='__main__':
    for arg in sys.argv[2:]:
        a,b,step,limit=map(int,arg.split(':'))
        for j in range(a,b,step):analyze(j,min(j+step,b),limit)
