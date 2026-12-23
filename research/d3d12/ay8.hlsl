ByteAddressBuffer inputData : register(t0);
RWByteAddressBuffer result : register(u0);
float4 load4(uint i){return asfloat(inputData.Load4(16*i));}
float edge(float2 a,float2 b,float2 p){
    precise float e=(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
    return e;
}
float texRatio(float x,float y) {
    precise float q=x/y;
    uint a=asuint(abs(x)),b=asuint(abs(y));
    uint ex=a>>23,ey=b>>23;
    if(ex==0 || ey==0 || ex>=255 || ey>=255 || q<1.17549435e-38) return q;
    a=(a&0x7fffffu)|0x800000u;
    b=(b&0x7fffffu)|0x800000u;
    uint shift=a<b ? 24 : 23;
    uint e=ex+127u-ey-(shift-23u);
    if(e==0 || e>254) return q;
    uint bits=asuint(q);
    [unroll] for(int step=0;step<2;step++){
        uint m=bits-((e-1)<<23);
        int twice=asint(2u*(m*b-(a<<shift)));
        int limit=int(b)-int(bits&1u);
        bits+=uint(twice>limit ? -1 : (twice < -limit ? 1 : 0));
    }
    return asfloat(bits);
}
float plane(uint i,float3 weights,float area){
    uint base=3+i*2;
    precise float2 numerator=weights.x*load4(base).xy+weights.y*load4(base).zw+weights.z*load4(base+1).xy;
    precise float2 coord=float2(texRatio(numerator.x,area),texRatio(numerator.y,area));
    uint width=i==2?640:320;
    uint2 xy=uint2(clamp(coord,0,float2(width-1,i==2?511:255)));
    uint offset=512+81920*i+xy.y*width+xy.x;
    uint v=(inputData.Load(offset&~3u)>>((offset&3)*8))&255;
    return asfloat(inputData.Load(492032+4*v));
}
[numthreads(8,8,1)]
void reduce(uint3 id:SV_DispatchThreadID){
    uint index=4*(id.y*640+id.x);
    uint src=inputData.Load(493056+index);
    float2 a=load4(0).xy,b=load4(0).zw,c=load4(1).xy,p=float2(id.xy)+0.5;
    float4 bounds=load4(2);
    if(any(id.xy<bounds.xy)||any(id.xy>=bounds.zw)){result.Store(index,src);return;}
    precise float3 w=float3(edge(b,c,p),edge(c,a,p),edge(a,b,p));
    uint flags=asuint(load4(1).w);
    if(!(all(w>=0)||all(w<=0)) || (w.x==0 && !(flags&1)) ||
       (w.y==0 && !(flags&2)) || (w.z==0 && !(flags&4))){result.Store(index,src);return;}
    float area=load4(1).z;
    float u=plane(0,w,area),v=plane(1,w,area),y=plane(2,w,area);
    precise float4 r=clamp(u*load4(9)*float4(1,1,1,-1)+load4(10)*float4(-1,-1,-1,1),-1,1);
    r=clamp(v*load4(11)*float4(1,1,1,-1)+r,-1,1);
    r=clamp(u*load4(13)+r,-1,1);
    r=clamp(2*(load4(15)*y+r),-1,1);
    r=clamp(r*load4(17)+load4(18)*r.w,-1,1);
    uint4 q=uint4(saturate(r)*255+0.5);
    uint packed=(q.w<<24)|(q.x<<16)|(q.y<<8)|q.z;
    uint disabled=inputData.Load(304);
    result.Store(index,(packed&~disabled)|(src&disabled));
}
