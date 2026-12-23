"""Usage: python -B voice_report.py CAPTURE FIRST_SHOT LAST_SHOT VOICE [VOICE ...]
Read-only reconstruction for the measured mono, all-bin VP profile.
Numbers are guest slots. Verify base/extent before comparing across runs.
"""
from voice_levels import p, shots, np, get, sys
from collections import Counter

c=np.memmap(p/"calls.bin",mode="r",dtype=[("t","i8"),("tid","u4"),("fn","u4"),("ret","u4"),("arg","u4"),("v","u4"),("reserved","u4")],shape=((p/"calls.bin").stat().st_size//32,))
def calls(a,b):
 return c[(c['t']>=shots[a])&(c['t']<shots[b])]
def breakdown(a,b,ids):
    z=get(a,b)
    m=z[z['v']==256]
    rows=z[(z['v']<256)&(z['frame']<=m[-1]['frame'])]
    assert np.all(m['flags']==1) and not (rows['flags']&3).any()
    k=np.searchsorted(m['frame'],rows['frame'])
    assert (m['frame'][k]==rows['frame']).all()
    src=rows['x'][:,:,0,None]
    target=np.isin(rows['v'],ids)
    def render(mask):
        bus=np.zeros_like(m["x"])
        g=np.stack([(rows['gain']*mask*((rows['bin']&1)==side)).sum(1) for side in range(2)],axis=1)
        np.add.at(bus,k,src*g[:,None,:])
        return bus
    mix=m['x']
    rebuilt=render(True)
    primary=render(rows['bin']<2)
    pair=render(target[:,None])
    rest=mix-pair
    def rms(x):return np.sqrt(np.mean(x*x))
    print(a,b,ids,'max error %.7f mix %.4f pair %.4f rest %.4f primary %.4f primary peak %.3f clip %.3f%%'%(np.max(np.abs(rebuilt-mix)),rms(mix),rms(pair),rms(rest),rms(primary),np.abs(primary).max(),100*np.mean(np.abs(primary)>1)))
    j=np.unravel_index(np.argmax(abs(mix)),mix.shape)
    print('peak %.3f pair %.3f primary %.3f'%(mix[j],pair[j],primary[j]))
def pre(a,b,ids):
 z=get(a,b)
 for i in ids:
  u=z[z["v"]==i];v=z[z["v"]==i+512]
  if not len(u):continue
  _,j,k=np.intersect1d(u['frame'],v['frame'],return_indices=True)
  print(a,b,i,'blocks',len(u),'raw rms %.4f filtered %.4f filter max %.5f'%(np.sqrt((v['x'][k,:,0]**2).mean()),np.sqrt((u['x'][j,:,0]**2).mean()),np.abs(v['x'][k,:,0]-u['x'][j,:,0]).max()),'gain min/max',np.min(u['gain'],0).round(3),np.max(u['gain'],0).round(3))

def pitch(a,b,i):
 s=c[(c['fn']==0)&(c['v']==i)&(c['t']<shots[b])]
 e=s[s['ret']==0x308]
 env=e['arg'][max(0,np.searchsorted(e["t"],shots[a])-1):]>>24
 t=s[(s['ret']==0x37c)&(s['t']>=shots[a])]['arg'].view('<i4')>>16
 u=get(a,b);u=u[u['v']==i]
 if not len(u) or not len(t) or not len(env):return
 size=int(u['end'][0])+1
 step=np.diff(u['pos'].astype(int))%size
 if len(np.unique(u['base']))!=1 or len(np.unique(u['end']))!=1 or t.min()!=t.max() or env.any():return
 print(a,b,i,'env',np.unique(env),'pitch',t.min(),t.max(),'blocks',len(u),'size',size,'step',np.unique(step)[:5],'requested Hz',round(48000*2**(float(np.median(t))/4096)))

def report(a,b,ids):
    if shots[b]>=c[-1]['t']:
        raise ValueError("Calls do not cover selected shots")
    s=calls(a,b)
    f=s[s['fn']!=0]
    fe=s[s['fn']==0]
    print("DSOUND entries/distinct/missing return",len(f),len(np.unique(f['fn'])),sum(f['ret']==0))
    print("FE methods/distinct",len(fe),len(np.unique(fe['ret'])))
    for name,method in [('on',0x124),('off',0x128)]:
        print(name,Counter(int(i)&65535 for i in fe[fe['ret']==method]['arg']))
    for i in ids:
        h=fe[fe['v']==i]
        print(i,"volume writes",np.isin(h['ret'],[0x360,0x364,0x368]).sum(),
              "bases",list(map(hex,np.unique(h[h['ret']==0x3a0]['arg']))))
    for i in ids: pitch(a,b,i)
    pre(a,b,ids)
    breakdown(a,b,ids)

if __name__=='__main__':
    first,last,*ids=map(int,sys.argv[2:])
    if not ids:raise ValueError(__doc__)
    report(first,last,ids)
