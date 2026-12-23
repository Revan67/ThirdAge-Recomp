"""Run with a private voice-levels capture and shot range from a VS x64 prompt."""
import ctypes as ct
import subprocess, tempfile, sys
from pathlib import Path
import numpy as np
from voice_levels import get

here=Path(__file__).resolve().parent
u=get(int(sys.argv[2]),int(sys.argv[3]))
# Concatenate observed windows as a test vector, not continuous gameplay.
x=np.ascontiguousarray(u[np.isin(u["v"],[580,581,584,585])]["x"][:1024,:,0].reshape(-1,2))
assert x.shape[0]>=8192 and np.any(x)
with tempfile.TemporaryDirectory(dir="dump/analysis") as temp:
    path=Path(temp).resolve()
    (path/"probe.c").write_text("""
#include <math.h>
#include <string.h>
#include "voice_rate.h"
typedef struct { float (*x)[2]; int left; } Input;
static int read_frames(void *ptr,float out[][2],int n) {
    Input *in=ptr;
    if(n>in->left)n=in->left;
    if(n>11)n=11; /* force partial pulls even within a block */
    memcpy(out,in->x,n*sizeof(*out));
    in->x+=n;in->left-=n;
    return n;
}
__declspec(dllexport) int change(float x[][2],float y[][2]) {
    VoiceRate a={0},b={0};
    Input one={x,100},two={x+128,100};
    if(rate_block(&a,y,7,2,read_frames,&one)!=7)return -1;
    if(rate_block(&b,y+7,5,1,read_frames,&two)!=5)return -1;
    if(rate_block(&a,y+12,11,1,read_frames,&one)!=11)return -1;
    memset(&a,0,sizeof(a));
    if(rate_block(&a,y+23,9,2,read_frames,&one)!=9)return -1;
    return 100-one.left;
}
__declspec(dllexport) int test(float x[][2],int len,float y[][2],int n,float ratio,int block) {
    VoiceRate state={0};
    Input in={x,len};
    for(int i=0;i<n;i+=block) {
        int k=n-i<block?n-i:block;
        int done=rate_block(&state,y+i,k,ratio,read_frames,&in);
        if(done!=k)return -(i+done+1);
    }
    return len-in.left;
}
""")
    subprocess.run(["cl","/nologo","/LD","/O2","/I"+str(here),"probe.c"],cwd=path,check=True)
    dll=ct.CDLL(str(path/"probe.dll"))
    import _ctypes
    try:
        def run(rate,block,length=len(x)):
            y=np.zeros((4096,2),np.float32)
            count=dll.test(ct.c_void_p(x.ctypes.data),length,ct.c_void_p(y.ctypes.data),len(y),ct.c_float(rate),block)
            return count,y
        for r in (1,2,2**(2972/4096),2**(3185/4096),0.5,0.8):
            r=np.float32(r)
            n,y=run(r,32)
            t=np.arange(1,len(y)+1)/float(r)
            assert n==int(np.ceil(t[-1]))
            for block in (1,17,4096):
                m,z=run(r,block)
                assert m==n and np.array_equal(y,z)
            if r>=1:
                ref=np.stack([np.interp(t,np.arange(1,n+1),a) for a in x[:n].T],axis=1)
            else:
                integral=np.vstack([np.zeros(2),x[:n].cumsum(axis=0,dtype=float)])
                ref=np.diff(np.stack([np.interp(np.r_[0,t],np.arange(n+1),a) for a in integral.T],axis=1),axis=0)*r
            error=np.max(abs(y-ref))
            assert error<=1e-7
            print(float(r),n,error)
        assert run(2,32,17)[0]==-35
        out=np.empty((32,2),np.float32)
        assert dll.change(ct.c_void_p(x.ctypes.data),ct.c_void_p(out.ctypes.data))==20
        assert np.array_equal(out[7:12],x[128:133])
        assert np.array_equal(out[12:23],(x[3:14]+x[4:15])*0.5)
        assert np.array_equal(out[23:25],np.repeat(x[15:16],2,axis=0))
        print("Partial pulls, EOF, independent voices, rate change and reset passed")
    finally:
        _ctypes.FreeLibrary(dll._handle)
