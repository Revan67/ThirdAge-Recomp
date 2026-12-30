// Each pass owns its tile lists, transfer buffers and validity history.
// The same compute program handles all modes, including depth writes.
struct FogPass {
    Resource upload, local, gpu, readback;
    UINT64 valid[2][29]{};
    UINT length[24]{};
    static constexpr UINT plane=640*464, tiles=40*29;
    std::vector<UINT> bins[tiles], stream;
    // Called on the context's render thread, both at warmup and for lazy users.
    static void prepare(Context& ctx) {
        if(ctx.fogPipeline) return;
        ComPtr<ID3D12RootSignature> root;
        ComPtr<ID3D12PipelineState> pipeline;
        D3D12_ROOT_PARAMETER params[3]{};
        params[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        params[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        params[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        params[2].Constants={0,0,3};
        D3D12_ROOT_SIGNATURE_DESC desc{3,params};
        ComPtr<ID3DBlob> blob,err,cs;
        check(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&blob,&err));
        check(ctx.device->CreateRootSignature(0,blob->GetBufferPointer(),blob->GetBufferSize(),IID_PPV_ARGS(&root)));
        static const char source[]=
#include "guest_divide.inc"
R"(
ByteAddressBuffer inputData:register(t0);
RWByteAddressBuffer outputData:register(u0);
cbuffer Region:register(b0){uint2 origin;uint rowWidth;};
static const uint tileTable=2*640*464+24*16384;
uint word(uint i){return inputData.Load(4*i);}
uint3 rgb(uint c){return ((c>>uint3(0,5,11))&uint3(31,63,31))*255u/uint3(31,63,31);}
uint4 tap(uint addr,uint size,int2 xy,bool clamped,uint height){
    uint2 t=clamped?uint2(clamp(xy,0,int(size)-1)):(uint2(xy)&uint2(size-1,height-1));
    uint k=4*(t.y%4)+t.x%4;
    uint2 b=inputData.Load2(4*addr+8*((t.y/4)*(size/4)+t.x/4));
    uint i=(b.y>>(2*k))&3;
    uint3 x=rgb(b.x),y=rgb(b.x>>16);
    bool four=(b.x&65535)>(b.x>>16);
    if(!four && i==3)return 0;
    return uint4(i==0?x:i==1?y:!four?(x+y)/2:i==2?(2*x+y)/3:(x+2*y)/3,255);
}
float4 filtered(uint addr,uint size,float2 uv,bool clamped,uint height){
    precise float2 q=uv-0.5;
    int2 p=int2(floor(q));
    precise float2 f=q-p;
    precise float4 a=tap(addr,size,p,clamped,height),b=tap(addr,size,p+int2(1,0),clamped,height);
    precise float4 c=tap(addr,size,p+int2(0,1),clamped,height),d=tap(addr,size,p+1,clamped,height);
    a+=(b-a)*f.x;
    c+=(d-c)*f.x;
    precise float4 result=a+(c-a)*f.y;
    return result;
}
float3 glowTap(uint2 p){
    return (word(2*640*464+p.y*256+p.x)>>uint3(0,8,16))&255;
}
uint4 menuGlowSample(float2 uv){
    // Keep the four linear taps inside the final reduction in the atlas.
    precise float2 q=clamp(uv-0.5,float2(132,4),float2(195,67));
    uint2 lo=uint2(q),hi=min(lo+1,uint2(195,67));
    precise float2 f=q-lo;
    precise float3 a=glowTap(lo),b=glowTap(uint2(hi.x,lo.y));
    precise float3 c=glowTap(uint2(lo.x,hi.y)),d=glowTap(hi);
    a+=(b-a)*f.x;
    c+=(d-c)*f.x;
    return uint4(a+(c-a)*f.y+0.5,255);
}
uint4 decode(uint addr,uint size,int2 uv,uint flags){
    uint2 extent=uint2(size,flags>>16);
    uint2 t=(flags&16)?uint2(clamp(uv,0,int2(extent)-1)):(uint2(uv)&(extent-1));
    uint k=4*(t.y%4)+t.x%4;
    uint4 b=inputData.Load4(4*addr+16*((t.y/4)*(size/4)+t.x/4));
    uint alpha=((b[k/8]>>(4*(k%8)))&15)*17;
    if(flags&8192){
        // BC3 alpha has two endpoints and sixteen little-endian 3-bit
        // selectors. Texel five straddles the two input words.
        uint a=b.x&255, d=(b.x>>8)&255, bit=16+3*k;
        uint s=(bit>=32 ? b.y>>(bit-32) : (b.x>>bit)|(b.y<<(32-bit)))&7;
        uint n=a>d?7:5;
        if(s<2)alpha=s?d:a;
        else if(n==5 && s>=6)alpha=s==7?255:0;
        else alpha=((n+1-s)*a+(s-1)*d)/n;
    }
    uint i=(b.w>>(2*k))&3;
    uint3 x=rgb(b.z),y=rgb(b.z>>16);
    return uint4(i==0?x:i==1?y:i==2?(2*x+y)/3:(x+2*y)/3,alpha);
}
float4 vertex(uint i){return asfloat(inputData.Load4(4*i));}
float4 triSample(uint addr,uint level,float2 uv){
    uint start=addr+((8192u*4u - (8192u*4u>>(2*level)))/3u);
    return filtered(start,256u>>level,uv/float(1u<<level),false,256u>>level);
}
uint4 cameraSample(uint base,float2 uv,float div,float4 a,float4 b,float4 c){
    precise float2 ga=float2(b.y-c.y,c.x-b.x)*a.w;
    precise float2 gb=float2(c.y-a.y,a.x-c.x)*b.w;
    precise float2 gc=float2(a.y-b.y,b.x-a.x)*c.w;
    precise float2 gw=ga+gb+gc;
    precise float2 gu=ga*vertex(base+4).x+gb*vertex(base+14).x+gc*vertex(base+24).x-uv.x*gw;
    precise float2 gv=ga*vertex(base+4).y+gb*vertex(base+14).y+gc*vertex(base+24).y-uv.y*gw;
    precise float2 du=float2(guestDivide(gu.x,div),guestDivide(gu.y,div));
    precise float2 dv=float2(guestDivide(gv.x,div),guestDivide(gv.y,div));
    precise float2 rho=du*du+dv*dv;
    precise float lod=clamp(0.5*log2(max(max(rho.x,rho.y),1e-25))+asfloat(word(base+33)),0,3);
    uint l=uint(lod),addr=word(base+30);
    precise float4 lo=triSample(addr,l,uv);
    if(lod>l)lo+=(triSample(addr,l+1,uv)-lo)*(lod-l);
    return uint4(lo+0.5);
}
float edge(float2 a,float2 b,float2 p){
    precise float e=(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
    return e;
}
bool top(float2 a,float2 b){return b.y<a.y || (b.y==a.y && b.x>a.x);}
[numthreads(16,16,1)]
void main(uint3 tid:SV_DispatchThreadID){
    uint2 id=origin+tid.xy;
    // Pack only the covered span of each 16-row band into the readback.
    uint band=tileTable+40*29+2+3*(id.y/16);
    uint x0=word(band), span=word(band+1);
    if(id.x<x0 || id.x-x0>=span)return;
    uint pixel=id.y*640+id.x;
    uint index=tileTable+(id.y/16)*40+id.x/16;
    uint region=word(tileTable+40*29+1);
    bool depthOnly=(region&8)!=0;
    uint dst=0;
    [branch] if(!depthOnly)dst=word(pixel);
    uint dstZ=0;
    if(region&4)dstZ=word(pixel+640*464);
    if(id.x>=32 && id.x<608 && id.y>=16){
        uint4 shifts=uint4(0,8,16,24);
        uint4 d=(dst>>shifts)&255;
        uint zmin=0;
        [branch] if(region&2)zmin=word(pixel+640*464)>>8;
        float2 p=float2(id.xy)+0.5;
        uint end=word(index+1);
        for(uint j=word(index);j<end;j++){
            uint base=word(j);
            uint flags=word(base+32);
            float4 a=vertex(base),b=vertex(base+10),c=vertex(base+20);
            precise float area=edge(a.xy,b.xy,c.xy);
            precise float3 e=float3(edge(b.xy,c.xy,p),edge(c.xy,a.xy,p),edge(a.xy,b.xy,p));
            if(area==0 || any(area>0 ? e<0 : e>0))continue;
            if((region&1)!=0 && ((e.x==0 && top(b.xy,c.xy)!=(area>0)) ||
               (e.y==0 && top(c.xy,a.xy)!=(area>0)) ||
               (e.z==0 && top(a.xy,b.xy)!=(area>0))))continue;
            precise float z=guestDivide(e.x*a.z+e.y*b.z+e.z*c.z,area);
            // A clipped UI mask writes D24 before the next draw reads it.
            // Keep guest order within a tile, including overlapping strips.
            [branch] if(depthOnly){
                if(!isfinite(z))continue;
                if(region&128)z=clamp(z,0.0,16777215.0);
                else if(z<0 || z>16777215)continue;
                uint value=uint(z)+uint(frac(z)>=0.5);
                uint old=dstZ>>8, func=(region>>4)&7;
                // NEVER, LT, EQ, LE, GT, NE, GE, ALWAYS.
                uint relation=value<old ? 1u : value==old ? 2u : 4u;
                if(func&relation)dstZ=(value<<8)|(dstZ&255);
                continue;
            }
            if(z<0 || z>16777215 || ((flags&2)==0 && uint(z)+uint(frac(z)>=0.5)<zmin))continue;
            precise float3 w=e*float3(a.w,b.w,c.w);
            precise float div=w.x+w.y+w.z;
            precise float2 numUV=(w.x*vertex(base+4).xy+w.y*vertex(base+14).xy+w.z*vertex(base+24).xy);
            precise float2 uv=float2(guestDivide(numUV.x,div),guestDivide(numUV.y,div));
            precise float4 numColor=(w.x*vertex(base+6)+w.y*vertex(base+16)+w.z*vertex(base+26));
            precise float4 col;
            [unroll] for(uint channel=0;channel<4;channel++)
                col[channel]=guestDivide(numColor[channel],div);
            precise float4 src=saturate(col.bgra);
            if(flags&1024){
                uint2 t=uint2(clamp(int2(floor(uv)),0,(flags&2048)?511:255));
                uint4 texel;
                [branch] if(flags&16384)texel=menuGlowSample(uv);
                else if(flags&2048){
                    uint offset=t.y*512+t.x;
                    uint alpha=(word(2*640*464+offset/4)>>(8*(offset%4)))&255;
                    texel=uint4(255,255,255,alpha);
                }else texel=((word(2*640*464+t.y*256+t.x)|((flags&4096)?0u:0xff000000u))>>shifts)&255;
                src=saturate(2*(float4(texel)/255)*vertex(base+6).bgra);
            }else if((flags&4)==0){
                uint4 t;
                [branch] if(flags&512){
                    uint2 at=uint2(int2(floor(uv)))&127;
                    t=(word(word(base+30)+128*at.y+at.x)>>shifts)&255;
                }else if((flags&384)==128)t=cameraSample(base,uv,div,a,b,c);
                else if(flags&8)t=uint4(filtered(word(base+30),word(base+31),uv,(flags&16)!=0,flags>>16)+0.5);
                else t=decode(word(base+30),word(base+31),int2(floor(uv)),flags);
                src=saturate(2*(float4(t)/255)*col.bgra);
                if(flags&512)src=float4(float3(t.rgb)/255,saturate(float(t.a)/255*col.a));
                else if((flags&384)==128)src.rgb=saturate((float3(t.rgb)/255)*col.bgr);
                if(flags&32)src.a=saturate(float(t.a)/255*col.a);
            }
            uint4 s=uint4(src*255+0.5);
            if((flags&64) && s.a<2)continue;
            if(flags&128){
                if(!s.a)continue;
                zmin=uint(z)+uint(frac(z)>=0.5);
                dstZ=(zmin<<8)|(dstZ&255);
            }
            if(flags&256){if(s.a)d=s;continue;}
            d=min(255u,(s*s.w+d*((flags&1)!=0?255u:255u-s.w)+127u)/255u);
        }
        dst=d.x|(d.y<<8)|(d.z<<16)|(d.w<<24);
    }
    uint outIndex=word(band+2)+(id.y%16)*span+id.x-x0;
    if(depthOnly)outputData.Store(outIndex*4,dstZ);
    else if(region&4)outputData.Store2(outIndex*8,uint2(dst,dstZ));
    else outputData.Store(outIndex*4,dst);
})";
        auto hr=D3DCompile(source,sizeof(source)-1,nullptr,nullptr,nullptr,"main","cs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&cs,&err);
        if(FAILED(hr) && err) fprintf(stderr,"%s",(char*)err->GetBufferPointer());
        check(hr);
        D3D12_COMPUTE_PIPELINE_STATE_DESC p{};
        p.pRootSignature=root.Get(); p.CS={cs->GetBufferPointer(),cs->GetBufferSize()};
        check(ctx.device->CreateComputePipelineState(&p,IID_PPV_ARGS(&pipeline)));
        // Publish only after both creations succeed. Failed attempts can retry.
        ctx.fogRoot=std::move(root);
        ctx.fogPipeline=std::move(pipeline);
    }
    explicit FogPass(Context& ctx) {
        prepare(ctx);
        D3D12_RESOURCE_DESC buf{D3D12_RESOURCE_DIMENSION_BUFFER,0,8*plane,1,1,1,DXGI_FORMAT_UNKNOWN,{1,0},
            D3D12_TEXTURE_LAYOUT_ROW_MAJOR,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
        gpu=ctx.allocate(buf,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        readback=ctx.buffer(8*plane,true);
    }
    // A depth pass has no color plane or materials. The caller publishes
    // synchronously because a software draw may immediately consume this Z.
    void runDepth(Context& ctx,const PgraphProjectiveVertex* v,UINT count,
                  UINT* depth,UINT func,bool clampZ){
        if(!depth || !v || !count || count%3 || func<0x200 || func>0x207)
            throw std::runtime_error("invalid depth-only submission");
        run(ctx,v,{count},nullptr,0,nullptr,nullptr,nullptr,depth,0,0,nullptr,depth,nullptr,func,clampZ);
    }
    static constexpr UINT menuBC2=19, menuBC3=20, menuGlow=21;
    void run(Context& ctx,const PgraphProjectiveVertex* v,const std::vector<UINT>& counts,
             const UINT* slots,UINT materials,const PgraphProjectiveDraw* states,
             const BYTE* const* textures,UINT* color,const UINT* depth,UINT flatMode=0,UINT effect=0,const float* biases=nullptr,UINT* writeZ=nullptr,const BYTE* image=nullptr,
             UINT depthFunc=0,bool clampZ=false){
        const bool depthOnly=depthFunc!=0;
        const bool menuTexture=effect==menuBC2 || effect==menuBC3;
        const bool blendGroup=effect==13 || effect==14 || effect==16;
        static_assert(sizeof(*v)==40);
        for(auto& bin:bins)bin.clear();
        // The first two planes and each BC2 slot have stable device offsets.
        // Geometry and ordered tile lists alone change size between groups.
        constexpr UINT slotWords=16384;
        constexpr UINT dynamic=2*plane+24*slotWords;
        stream.resize(dynamic+tiles+2+29*3);
        static const bool edges=[]{
            const char* value=getenv("RECOMP_NV2A_PROJECTIVE_EDGE_RULE");
            return value && strcmp(value,"1")==0;
        }();
        // Count the glow strip's shared diagonal once during the additive blend.
        stream[dynamic+tiles+1]=effect==menuGlow || (edges && !image && (!flatMode || flatMode>2));
        auto append=[&](const void* ptr,UINT bytes){
            UINT start=UINT(stream.size());
            stream.resize(start+bytes/4);
            memcpy(stream.data()+start,ptr,bytes);
            return start;
        };
        UINT offsets[24];
        // ALWAYS still needs the previous stencil and uncovered pixels.
        bool needDepth=depthOnly;
        for(UINT i=0;i<materials;++i){
            auto& m=states[i];
            UINT n=m.texture_width;
            if(blendGroup && !m.texture_bytes && !n && !m.texture_height &&
               !m.depth_write && m.depth_func==7 && (m.alpha_ref==4 || m.alpha_ref==6)){
                offsets[i]=0;
                continue;
            }
            if(menuTexture){
                if(!n || n>512 || n%4 || !m.texture_height || m.texture_height>256 || m.texture_height%4 ||
                   m.texture_bytes!=n*m.texture_height || m.texture_bytes>4*slotWords || m.mip_count!=1 ||
                   m.filter_linear || m.depth_write || m.depth_func!=7 || m.alpha_func!=6 || m.alpha_ref!=2 ||
                   m.address_u!=3 || m.address_v!=3)throw std::runtime_error("unexpected menu texture");
            }else if(effect==18){
                if(!writeZ || !m.depth_write || m.depth_func!=6 || !m.filter_linear ||
                   m.mip_count!=1 || (n!=128 && n!=256) || (m.texture_height!=64 && m.texture_height!=128 && m.texture_height!=256) ||
                   m.texture_bytes!=n*m.texture_height/2 || m.address_u!=1 || m.address_v!=1)
                    throw std::runtime_error("unexpected depth effect");
            }else if(effect==11 && m.alpha_ref==256){
                if(!writeZ || n!=128 || m.texture_height!=128 || m.texture_bytes!=65536 ||
                   m.mip_count!=1 || m.filter_linear || !m.depth_write || m.depth_func!=6 ||
                   m.address_u!=1 || m.address_v!=1)throw std::runtime_error("unexpected palette");
            }else if(effect==11){
                if(!biases || !writeZ || n!=256 || m.texture_height!=256 || m.texture_bytes!=43520 ||
                   m.mip_count!=4 || m.mip_first || m.mip_last!=3 || !m.filter_linear ||
                   !m.depth_write || m.depth_func!=6 || m.address_u!=1 || m.address_v!=1)
                    throw std::runtime_error("unexpected camera material");
            }else if(effect==3 && n!=m.texture_height){
                const bool clamped=n==64 && m.texture_height==32 && m.depth_func==6 && m.address_u==3;
                const bool wrapped=n==128 && m.texture_height==256 && m.depth_func==7 && m.address_u==1;
                if((!clamped && !wrapped) || m.address_v!=m.address_u || m.texture_bytes!=n*m.texture_height ||
                   m.mip_count!=1 || m.filter_linear || m.depth_write || m.alpha_func!=7)
                    throw std::runtime_error("unexpected reward effect");
            }else if(effect){
                const bool bc1=blendGroup?m.filter_linear!=0:effect==8 || effect==15 || effect==17;
                const bool clampedMist=effect==3 && n==128 && m.depth_func==6;
                if((n!=16 && n!=32 && n!=64 && n!=128 && n!=256) ||
                   (blendGroup ? (m.texture_height!=16 && m.texture_height!=32 && m.texture_height!=64) : m.texture_height!=n) || m.texture_bytes>4*slotWords ||
                   m.texture_bytes!=n*m.texture_height/(bc1?2:1) || m.mip_count!=1 ||
                   !!m.filter_linear!=bc1 || m.depth_write || (m.depth_func!=6 && m.depth_func!=7) ||
                   m.address_u!=m.address_v || (m.address_u!=1 && !((blendGroup || bc1 || clampedMist) && m.address_u==3)))
                    throw std::runtime_error("unexpected blended material");
            }else if((n!=64 && n!=128) || m.texture_height!=n || m.texture_bytes!=n*n ||
               m.mip_count!=1 || m.filter_linear || m.depth_write ||
               (m.depth_func!=6 && !(m.depth_func==7 && n==128 && m.alpha_ref==768)) ||
               m.address_u!=1 || m.address_v!=1 || (m.alpha_ref!=768 && m.alpha_ref!=1024))
                throw std::runtime_error("unexpected fog material");
            offsets[i]=2*plane+i*slotWords;
        }
        for(UINT i=0;i<counts.size();++i){
            UINT tex=0,size=0,flags=6u | (flatMode&1u) | (flatMode==6 ? 64u : 0u);
            if(image)flags|=1024u|(flatMode==10?2048u:flatMode==15?4096u:0u);
            if(effect==menuGlow)flags|=16384u;
            // GEQUAL, alpha > 0, unblended diffuse color with depth write.
            if(flatMode==16){flags=4u|128u|256u;needDepth=true;}
            if(!flatMode && !depthOnly){
                auto& m=states[slots[i]];
                tex=offsets[slots[i]];
                size=m.texture_width;
                needDepth|=m.depth_func!=7;
                if(blendGroup && !size)flags=6u|(m.alpha_ref==6?64u:0u);
                else if(menuTexture)flags=2u|16u|32u|64u|(effect==menuBC3?8192u:0u);
                else if(effect==18)flags=128u|256u|8u;
                else if(effect==11)flags=128u | (m.alpha_ref==256?512u:0u);
                else if(effect)flags=(blendGroup ? 32u : 1u) |
                    (m.depth_func==7?2u:0u) | (m.filter_linear?8u:0u) | (m.address_u==3?16u:0u) |
                    (blendGroup && m.alpha_func==6?64u:0u) | (effect==17?256u:0u);
                else flags=(m.alpha_ref==768 ? 1u : 0u) | (m.depth_func==7 ? 2u : 0u);
            }
            if(!flatMode && !depthOnly)flags|=states[slots[i]].texture_height<<16;
            for(UINT j=0;j<counts[i];j+=3,v+=3){
                // Both admitted blends scale the source by source alpha.
                // An identically zero interpolant cannot affect color or Z.
                if(!depthOnly && v[0].diffuse[3]==0 && v[1].diffuse[3]==0 && v[2].diffuse[3]==0)continue;
                UINT base=append(v,120);
                stream.push_back(tex);
                stream.push_back(size);
                stream.push_back(flags);
                if(effect==11)append(biases+slots[i],4);
                int lo[2]={39,28},hi[2]={0,0};
                for(int k=0;k<3;k++)for(int a=0;a<2;a++){
                    float q=v[k].position[a];
                    if(!std::isfinite(q))throw std::runtime_error("invalid fog coordinate");
                    int tile=int(std::clamp(q/16,0.f,a?28.f:39.f));
                    lo[a]=std::min(lo[a],tile);hi[a]=std::max(hi[a],tile);
                }
                for(int y=lo[1];y<=hi[1];y++)for(int x=lo[0];x<=hi[0];x++)
                    bins[y*40+x].push_back(base);
            }
        }
        // Work only within the guest scissor. A bin bounds every possible
        // write, including partially covered tiles and shared edges.
        UINT* bands=stream.data()+dynamic+tiles+2;
        for(UINT y=0;y<29;++y){bands[3*y]=608;bands[3*y+1]=0;}
        UINT low=29, high=0, left=38, right=2;
        for(UINT y=1;y<29;++y)for(UINT x=2;x<38;++x)if(!bins[y*40+x].empty()){
            bands[3*y]=std::min(bands[3*y],16*x);
            bands[3*y+1]=16*(x+1);
            low=std::min(low,y); high=std::max(high,y+1);
            left=std::min(left,x); right=std::max(right,x+1);
        }
        if(low>=high) return;
        UINT packed=0;
        for(UINT y=low;y<high;++y){
            UINT* band=bands+3*y;
            if(band[1])band[1]-=band[0];
            band[2]=packed;
            packed+=16*band[1];
        }
        if(writeZ)stream[dynamic+tiles+1]|=4;
        if(depthOnly)stream[dynamic+tiles+1]|=8u|((depthFunc&7u)<<4)|(clampZ?128u:0u);
        else if(needDepth)stream[dynamic+tiles+1]|=2;
        for(UINT i=0;i<tiles;++i){
            stream[dynamic+i]=UINT(stream.size());
            stream.insert(stream.end(),bins[i].begin(),bins[i].end());
        }
        stream[dynamic+tiles]=UINT(stream.size());
        UINT64 bytes=stream.size()*4;
        if(!upload || upload->GetDesc().Width<bytes){
            memset(valid,0,sizeof(valid));
            memset(length,0,sizeof(length));
            upload=ctx.buffer(bytes+65536);
            local=ctx.allocate(upload->GetDesc(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
        }
        void* ptr;
        D3D12_RANGE empty{};
        check(upload->Map(0,&empty,&ptr));
        check(ctx.allocator->Reset());
        auto* list=ctx.list.Get();
        check(list->Reset(ctx.allocator.Get(),ctx.fogPipeline.Get()));
        // Synchronous retirement makes the previous input mirror immutable
        // until this point. Only skip identical bytes in this allocation.
        UINT begin=0,end=0;
        auto flush=[&](){
            if(end>begin){
                memcpy(static_cast<BYTE*>(ptr)+4*begin,stream.data()+begin,4*(end-begin));
                list->CopyBufferRegion(local.Get(),4*begin,upload.Get(),4*begin,4*(end-begin));
            }
        };
        auto dirty=[&](UINT start,UINT size){
            if(end!=start){flush();begin=start;}
            end=start+size;
        };
        for(UINT p=depthOnly?1u:0u;p<(needDepth?2u:1u);p++){
            const UINT* src=p?depth:color;
            for(UINT row=low;row<high;row++){
                const UINT start=row*16*640;
                UINT* mirror=stream.data()+p*plane+start;
                // Each tile bit covers all 16 rows. A narrow dispatch must
                // never mark its untouched neighbors coherent.
                const UINT* band=stream.data()+dynamic+tiles+2+3*row;
                if(!band[1])continue;
                const UINT startX=band[0]/16,endX=startX+band[1]/16;
                const UINT64 mask=(1ull<<endX)-(1ull<<startX);
                bool match=(valid[p][row]&mask)==mask;
                for(UINT y=0;match && y<16;++y){
                    UINT off=y*640+16*startX;
                    match=!memcmp(mirror+off,src+start+off,(endX-startX)*64);
                }
                if(match)continue;
                const bool narrow=endX-startX<=8;
                const UINT x0=narrow?startX:2, x1=narrow?endX:38;
                for(UINT y=0;y<16;++y){
                    UINT off=y*640+16*x0;
                    memcpy(mirror+off,src+start+off,(x1-x0)*64);
                    if(narrow)dirty(p*plane+start+off,(x1-x0)*16);
                }
                valid[p][row]|=(1ull<<x1)-(1ull<<x0);
                if(!narrow)dirty(p*plane+start,16*640);
            }
        }
        for(UINT i=0;i<materials;++i){
            const UINT len=states[i].texture_bytes;
            if(!len)continue;
            UINT* cached=stream.data()+offsets[i];
            if(length[i]==len && !memcmp(cached,textures[i],len)) continue;
            memcpy(cached,textures[i],len);
            length[i]=len;
            dirty(offsets[i],len/4);
        }
        if(image){
            constexpr UINT imageBytes=256*256*4;
            UINT* mirror=stream.data()+2*plane;
            if(length[0]!=imageBytes || memcmp(mirror,image,imageBytes)){
                memcpy(mirror,image,imageBytes);
                length[0]=imageBytes;
                dirty(2*plane,imageBytes/4);
            }
        }
        dirty(dynamic,UINT(stream.size())-dynamic);
        flush();
        upload->Unmap(0,nullptr);
        D3D12_RESOURCE_BARRIER input{};
        input.Transition={local.Get(),0,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
        list->ResourceBarrier(1,&input);
        list->SetComputeRootSignature(ctx.fogRoot.Get());
        list->SetComputeRootShaderResourceView(0,local->GetGPUVirtualAddress());
        list->SetComputeRootUnorderedAccessView(1,gpu->GetGPUVirtualAddress());
        const UINT width=(right-left)*16;
        const UINT rect[]={left*16,low*16,width};
        list->SetComputeRoot32BitConstants(2,3,rect,0);
        list->Dispatch(right-left,high-low,1);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition={gpu.Get(),0,D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&barrier);
        const UINT copied=packed*(writeZ && !depthOnly?8:4);
        list->CopyBufferRegion(readback.Get(),0,gpu.Get(),0,copied);
        ctx.submit();
        D3D12_RANGE range{0,copied};
        check(readback->Map(0,&range,&ptr));
        for(UINT row=low;row<high;++row){
            const UINT* band=stream.data()+dynamic+tiles+2+3*row;
            if(!band[1])continue;
            for(UINT y=0;y<16;++y){
                UINT off=(row*16+y)*640+band[0],src=band[2]+band[1]*y;
                if(depthOnly)memcpy(writeZ+off,(UINT*)ptr+src,band[1]*4);
                else if(writeZ){
                    for(UINT x=0;x<band[1];++x){
                        color[off+x]=((UINT*)ptr)[2*(src+x)];
                        writeZ[off+x]=((UINT*)ptr)[2*(src+x)+1];
                    }
                }else memcpy(color+off,(UINT*)ptr+src,band[1]*4);
            }
        }
        readback->Unmap(0,&empty);
    }
};
