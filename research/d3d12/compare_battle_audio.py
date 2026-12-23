"""Pass native then xemu private capture directories. Shot windows specific to _p5tbh3e and DgzPodrw."""
from voice_levels import get,np,sys,Path,re
def audit(a,b):
 u=get(a,b)
 v=u[u['v']<256]
 m=u[u['v']==256]
 row=np.searchsorted(m['frame'],v['frame'])
 bins=np.zeros((len(m),32,32),np.float32)
 for k in range(8):
    sample=v['x'][np.arange(len(v)),:,((v['flags']&1)*(k%2)).astype(int)]
    np.add.at(bins,(row,v['bin'][:,k]),sample*v['gain'][:,k,None])
 def db(y):
    return np.round(10*np.log10(np.maximum(1e-10,(y*y).mean((0,1)))),1)
 print(a,b,db(bins.transpose(0,2,1))[[0,1,2,3,4,5,10]],db(u[u['v']==257]['x']))
for a,b in [(163,168),(170,175),(182,187),(188,193),(193,208),(208,214),(217,219),(219,223),(224,229)]:audit(a,b)
p=Path(sys.argv[2])
shots=np.array([int(t) for t in re.findall(r'capture=\d+ monotonic_us=(\d+)',(p/'xemu.err').read_text(errors='ignore'))])
def read(name,dt):
 f=p/(name+'.bin');return np.memmap(f,mode='r',dtype=dt,shape=(f.stat().st_size//np.dtype(dt).itemsize,))
m=read('output','i8,(256,2)i2');g=read('bins','i8,(32,32)f4')
origin=float((p/'origin').read_text())
def interval(a,b):
 s,t=shots[a],shots[b]
 print(a,b,'clock',round(s/1e6-origin,1),round(t/1e6-origin,1))
 def subset(r):
    i,j=np.searchsorted(r['f0'],[s,t]);return r['f1'][i:j].astype(float)
 def db(y):
    return np.round(10*np.log10(np.maximum(1e-10,(y*y).mean((0,1)))),1)
 x=subset(g)
 y=subset(m)/32768
 dry=x[:,:2].transpose(0,2,1)*np.sqrt(.5)+.5*(x[:,2:3]+x[:,4:6]).transpose(0,2,1)
 print('monitor',db(y),'dry',db(dry),'speaker',db(x.transpose(0,2,1))[[0,1,2,3,4,5,10]],'peak',round(abs(y).max(),3))

for a,b in [(387,395),(417,424),(458,464),(465,473),(484,490),(490,502),(505,518)]:interval(a,b)
