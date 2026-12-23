"""Offline GPU differential check. All generated material stays under dump/analysis."""
from pathlib import Path
import collections, struct, subprocess, sys
from nv2a_hlsl import vertex, combiner, Unsupported

here=Path(__file__).resolve().parent
root=here.parents[1]
out=root/'dump/analysis/d3d12-replay'
src=root/'vendor/xboxrecomp/src'
dev=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat')
cmd=f'call "{dev}" -arch=x64 -no_logo && cl /nologo /std:c++17 /EHsc /O2 /fp:strict /I. /I"{src}/nv2a" /I"{src}/kernel" "{here}/shader_check.cpp" d3d12.lib dxgi.lib d3dcompiler.lib'
subprocess.run(cmd,cwd=out,shell=True,check=True)
rc=combiner(1,1,0x08040000,0x18140000,0x10c00,0x10c00,12,0x1c80)
samples=collections.defaultdict(list)
data=Path(sys.argv[1]).read_bytes()
i=0
while i+4<=len(data):
    n=struct.unpack_from('<I',data,i)[0]
    if not 1<=n<=136: raise ValueError('bad length')
    j=i+4+n*16
    if j+3328>len(data): break
    samples[data[i+4:j]].append(data[j:j+3328])
    i=j+3328
print('incomplete tail bytes',len(data)-i,flush=True)
tested=failed=0
for index,(code,records) in enumerate(samples.items()):
    try: shader,masks=vertex(list(struct.iter_unpack('<4I',code)))
    except Unsupported as e:
        print('unsupported',index,len(code)//16,len(records),e)
        continue
    name=f'vp{index}'
    print(name,'instructions',len(code)//16,flush=True)
    (out/(name+'.bin')).write_bytes(struct.pack('<18I',len(code)//16,len(records),*masks)+code+b''.join(records))
    (out/(name+'.hlsl')).write_text(shader+'\n'+rc+f'\n#define N {len(records)}\n'+"""
StructuredBuffer<float4> src:register(t0);
RWStructuredBuffer<float4> dst:register(u0);
void loadVertex(uint i, out float4 o[16]){
 float4 v[16],k[192];
 [unroll] for(uint a=0;a<16;a++)v[a]=src[i*208+a];
 [unroll] for(uint b=0;b<192;b++)k[b]=src[i*208+16+b];
 nvVP(v,k,o);
}
// Compile the raw guest outputs as a VS as well. Viewport conversion
// and triangle clipping are deliberately outside this validation adapter.
struct GuestOut { float4 pos:SV_Position; float4 data[15]:TEXCOORD0; };
GuestOut vs(uint i:SV_VertexID) {
 float4 o[16]; loadVertex(i,o);
 GuestOut result;
 result.pos=o[0];
 [unroll] for(uint j=1;j<16;j++) result.data[j-1]=o[j];
 return result;
}
[numthreads(64,1,1)] void main(uint i:SV_DispatchThreadID){
 if(i<65536) {
    float4 t=float4(i&255,i>>8,255-(i&255),255-(i>>8))/255.0;
    float4 color=float4(i>>8,i&255,255-(i>>8),255-(i&255))/255.0;
    dst[N*17+i]=abs(nvRC(t,color)-saturate(2*t*color));
 }
 if(i>=N)return;
 float4 o[16]; loadVertex(i,o);
 [unroll] for(uint c=0;c<16;c++)dst[i*17+c]=o[c];
 uint4 lane=uint4(0,1,2,3);
 dst[i*17+16]=nvRC(float4((i*37+lane*71)%256)/255,float4((i*97+lane*11)%256)/255);
}""")
    tested+=1
    failed+=subprocess.run([out/'shader_check.exe',name],cwd=out,timeout=45).returncode!=0
sys.exit(int(not tested or failed!=0))
