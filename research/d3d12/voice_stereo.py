"""Reconstruct both speaker matrices from private VP taps. Pass capture and shot pairs."""
from voice_levels import get, np, sys

def report(a,b):
 u=get(a,b)
 v=u[u['v']<256]
 m=u[u['v']==256]
 row=np.searchsorted(m['frame'],v['frame'])
 assert np.array_equal(m['frame'][row],v['frame'])
 bins=np.zeros((len(m),32,32),np.float32)
 for k in range(8):
    sample=v['x'][np.arange(len(v)),:,((v['flags']&1)*(k%2)).astype(int)]
    np.add.at(bins,(row,v['bin'][:,k]),sample*v['gain'][:,k,None])
 old=m['x']
 assert np.max(abs(old-np.stack((bins[:,::2].sum(1),bins[:,1::2].sum(1)),2)))<1e-5
 dry=(bins[:,:2]*np.sqrt(.5)+.5*(bins[:,2:3]+bins[:,4:6])).transpose(0,2,1)
 print(a,b,len(m),'peak/overs/rms')
 for name,x in [('old',old),('dry',dry)]:
    print(name,abs(x).max(),(abs(x)>1).sum(),np.mean(x*x)**.5)
 if np.any(u['v']==258):
    for tag in [257,258]:
        t=u[u['v']==tag]
        assert np.array_equal(t['frame'],m['frame'])
    assert abs(dry-u[u['v']==257]['x']).max()<1e-5
    y=u[u['v']==258]['x']
    assert abs(y).max()<=.980001 and abs(y).max()>0
    assert np.max(abs(dry[:,:,0]*y[:,:,1]-dry[:,:,1]*y[:,:,0]))<1e-5
    print('out',abs(y).max(),(abs(y)>1).sum(),np.mean(y*y)**.5)
for arg in sys.argv[2:]:
 report(*map(int,arg.split(':')))
