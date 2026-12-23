"""Offline replay of resampled tutorial capture 7p52jsc1. Pass capture directory."""
from voice_levels import get, np, p, shots
def inspect(a,b):
 u=get(a,b);v=u[u['v']<256];m=u[u['v']==256]; y=m['x']; idx=np.searchsorted(m['frame'],v['frame']);assert np.all(m['frame'][idx]==v['frame'])
 x=np.zeros_like(v['x']);direct=x.copy()
 for k in range(8):
  val=v['gain'][:,k,None]*v['x'][np.arange(len(v)),:,((v['flags']&1)*(k%2)).astype(int)]
  for ch in range(2):
   x[:,:,ch]+=val*((v['bin'][:,k,None]%2)==ch)
   direct[:,:,ch]+=val*(v['bin'][:,k,None]==ch)
 def mix(z):
  o=np.zeros_like(y);np.add.at(o,idx,z);return o
 z=mix(x);d=mix(direct); i,j,h=np.unravel_index(abs(y).argmax(),y.shape)
 print(a,b,'err',abs(z-y).max(),'over',np.sum(abs(y)>1),'direct',abs(d).max(),np.sum(abs(d)>1),'peak',i,j,h,y[i,j,h],d[i,j,h])
 return v,m,x,direct,idx,y,mix

c=np.memmap(p/'calls.bin',mode='r',dtype='i8,u4,u4,u4,u4,u4,u4',shape=((p/'calls.bin').stat().st_size//32,))
fe=c[(c['f1']==0)&(c['f3']>=512)&(c['f3']<=640)]
print("headroom events before, during",sum(fe['f0']<shots[163]),sum((fe['f0']>=shots[163])&(fe['f0']<shots[228])))
for l in (0,1,4,5,10):
 t=fe[(fe['f3']==512+l*4)&(fe['f0']<shots[218])]
 print(l,'last headroom',t['f4'][-1:]&7)
assert c[-1]['f0']>=shots[228]
for a,b in [(163,168),(170,175),(218,222)]:
 v,m,x,direct,idx,y,mix=inspect(a,b)
 assert np.max(abs(mix(x)-y))<1e-5
 assert np.all(m['flags']==1)
 i,j,h=np.unravel_index(abs(y).argmax(),y.shape)
 for l in np.unique(v['bin']):
  g=v['gain']*(v['bin']==l)
  mono=v['flags']&1==0
  f=v['x'][:,:,0]*g[:,::2].sum(1)[:,None]+v['x'][np.arange(len(v)),:,(~mono).astype(int)]*g[:,1::2].sum(1)[:,None]
  r1=np.zeros_like(y);np.add.at(r1[:,:,l%2],idx,f)
  if abs(r1).max()>.001: print('bin',l,round(float(r1[i,j,h]),4),'overs excluding',np.sum(abs(y-r1)>1))
 for voice in ([68,69] if a<218 else [74,79,90]):
  sel=v['v']==voice
  raw=get(a,b)
  pre=raw[raw['v']==voice+512]
  print(voice,'raw RMS',np.sqrt(np.mean(pre['x'][:,:,0]**2)),'route swing',np.ptp(v['gain'][sel],axis=0).max(),'at peak',x[sel&(idx==i),j,h],'RMS in',np.sqrt(np.mean(v['x'][sel,:,0]**2)),'max route gain range',np.ptp(v['gain'][sel].max(1)))
