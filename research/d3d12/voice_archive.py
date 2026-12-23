"""Compare complete sampled half-blocks to aligned mono Xbox ADPCM in local archives."""
from voice_levels import get, np, p, sys
from pathlib import Path
steps=np.array([7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767],dtype=np.int32)
changes=np.array([-1]*4+[2,4,6,8],np.int32)
def decode(d,h,first=32,width=32):
    v=d.view('<i2')[h//2].astype(np.int32)
    j=d[h+2].astype(np.int32)
    y=np.empty((64,len(h)),np.int16)
    y[0]=v
    for i in range(63):
        n=(d[h+4+i//2]>>(4*(i%2)))&15
        step=steps[j]
        delta=(step>>3)+(step>>2)*(n&1)+(step>>1)*((n>>1)&1)+step*((n>>2)&1)
        v=np.clip(v+np.where(n<8,delta,-delta),-32768,32767)
        j=np.clip(j+changes[n&7],0,88)
        y[i+1]=v
    return y[first:first+width].T.copy()
def match(path,windows,width=32,first=None):
    if first is None: first=64-width
    assert 0<=first<=64-width
    assert width in (16,32)
    stride=144*width//32
    d=np.memmap(path,mode='r',dtype='u1')
    table={}
    for label,pcm in windows.items():
        for i,row in enumerate(pcm):
            if row.max()!=row.min():table.setdefault(row.tobytes(),[]).append((label,i))
    hits={k:np.full(len(v),-1,np.int64) for k,v in windows.items()}
    for start in range(0,len(d)-35,4*1024*1024):
        h=np.arange(start,min(len(d)-35,start+4*1024*1024),4)
        h=h[(d[h+3]==0)&(d[h+2]<=88)]
        h=h[(d[h+2]!=0)|(d[h+4]!=0)|(d[h+5]!=0)]
        for addr,row in zip(h,decode(d,h,first,width)):
            for label,i in table.get(row.tobytes(),()):
                hits[label][i]=addr
    # An SCX record header can interrupt a 36-byte mono ADPCM block.
    # Only bridge observed header pairs between consecutive sampled rows.
    for label,hits_at in hits.items():
        for i in np.flatnonzero(hits_at<0):
            if i==0 or i+1>=len(hits_at) or hits_at[i-1]<0:continue
            off=int(hits_at[i-1])+stride
            if hits_at[i+1]!=off+stride+64:continue
            for cut in range(0,36,4):
                j=off+cut
                if d[j:j+4].tobytes()!=b'ONOS' or d[j+16:j+20].tobytes()!=b'TADS':continue
                block=np.concatenate((d[off:j],d[j+64:off+100]))
                if block[2]>88 or block[3]!=0:continue
                if np.array_equal(decode(block,np.array([0]),first,width)[0],windows[label][i]):
                    hits_at[i]=off
                    break
    return hits
if __name__=='__main__':
    windows={}
    half="--half" in sys.argv
    offsets=set()
    for arg in sys.argv[3:]:
        if arg=="--half": continue
        a,b,id=map(int,arg.split(':'))
        u=get(a,b)
        pcm=u[u['v']==512+id]['x'][:,:,0]
        offsets.update(np.unique((u[u['v']==id]['pos'].astype(int)-(16 if half else 32))%64))
        if half:
            # Each even time boundary lands on the original source frame.
            # Check every internal midpoint without assuming the preceding window.
            assert len(pcm) and np.array_equal(pcm[:,2::2],(pcm[:,1:-2:2]+pcm[:,3::2])*0.5)
            pcm=pcm[:,1::2]
        windows[arg]=np.rint(pcm*32768).astype('<i2')
    width=16 if half else 32
    if len(offsets)!=1: raise ValueError(f"Require one aligned offset, got {offsets}")
    for k,h in match(Path(sys.argv[2]),windows,width,int(offsets.pop())).items():
        found=h[h>=0]
        print(k,len(found),len(h),[hex(x) for x in found[:3]],'stride'+str(width*144//32),sum(np.diff(found)==width*144//32))
