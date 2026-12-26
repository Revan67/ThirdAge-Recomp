#pragma once
// A completed scale or alternating draw can supply the next input.
// Retain the fenced result and its identical readback together. The
// original guest write remains visible at every synchronization point.
struct ReductionSource {
    Resource gpu, mirror;
    bool valid=false;
    bool matches(const BYTE* src) const {
        if(!valid)return false;
        void* bytes;
        D3D12_RANGE range{0,256*256*4},empty{};
        check(mirror->Map(0,&range,&bytes));
        bool equal=!memcmp(bytes,src,range.End);
        mirror->Unmap(0,&empty);
        return equal;
    }
};
// Color-only 640x480 X8R8G8B8 -> 256x256 additive screen passes.
// One thread owns each destination pixel and processes triangles in order.
template<bool Flat=false, bool Pitched=false, bool AY8=false, bool Feedback=false, bool Ping=false, bool Scale=false> struct ScreenReduce {
    static constexpr UINT width=AY8?640:Flat?608:256, height=AY8?480:Flat?464:256;
    static constexpr UINT sourceBytes=Ping?256*256*4:Feedback?0:AY8?493056:Flat?0:640*480*4, targetBytes=width*height*4;
    static constexpr UINT maxVertices=48;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pipeline;
    Resource input, result, readback;

    explicit ScreenReduce(Context& ctx) {
        const char* shader=R"(
ByteAddressBuffer dataIn : register(t0);
#if SRC_W == 256
ByteAddressBuffer previous : register(t1);
#endif
RWByteAddressBuffer result : register(u0);
cbuffer Parameters : register(b0) { uint count; }
[numthreads(8,8,1)]
void reduce(uint3 id : SV_DispatchThreadID) {
#ifdef FLAT
    uint index=4*(id.y*608+id.x);
    uint sourceIndex=4*(id.y*INPUT_WIDTH+id.x);
    if (id.x<32 || id.y<16) { result.Store(index,dataIn.Load(sourceIndex)); return; }
#else
    uint index=4*(id.y*256+id.x);
#endif
    uint4 shift=uint4(16,8,0,24);
#ifdef FLAT
    uint4 dest=(dataIn.Load(sourceIndex)>>shift)&255;
#else
    uint4 dest=(dataIn.Load(SRC_W*SRC_H*4+index)>>shift)&255;
#endif
    float2 p=float2(id.xy)+0.5;
    [loop] for(uint i=0;i<count;i+=3) {
#ifdef FLAT
        uint base=INPUT_WIDTH*464*4+i*40;
#else
        uint base=(SRC_W*SRC_H+256*256)*4+i*40;
#endif
        float2 a=asfloat(dataIn.Load2(base));
        float2 b=asfloat(dataIn.Load2(base+40));
        float2 c=asfloat(dataIn.Load2(base+80));
        precise float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        precise float wc=(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
        precise float wa=(c.x-b.x)*(p.y-b.y)-(c.y-b.y)*(p.x-b.x);
        precise float wb=(a.x-c.x)*(p.y-c.y)-(a.y-c.y)*(p.x-c.x);
        // Both windings, all three edges inclusive, as in the CPU screen path.
        if (area==0 || !(all(float3(wa,wb,wc)>=0)||all(float3(wa,wb,wc)<=0))) continue;
#ifdef FLAT
        uint4 src=uint4(saturate(asfloat(dataIn.Load4(base+24)))*255.0+0.5);
        dest=(src*src.w+dest*(255-src.w)+127u)/255u;
#else
        precise float2 numerator=wa*asfloat(dataIn.Load2(base+16))+
            wb*asfloat(dataIn.Load2(base+56))+wc*asfloat(dataIn.Load2(base+96));
        precise float2 tex=numerator/area;
        precise float2 nearest=round(tex);
        tex=(nearest*area==numerator) ? nearest : tex;
        uint2 xy=uint2(clamp(tex,float2(0,0),float2(SRC_W-1,SRC_H-1)));
        #if SRC_W == 256
        uint pixel=previous.Load(4*(SRC_W*xy.y+xy.x));
#else
        uint pixel=dataIn.Load(4*(SRC_W*xy.y+xy.x));
#endif
#if SRC_W == 640 && !defined(SCALE_ALPHA)
        pixel|=0xff000000u;
#endif
        precise float4 sampleColor=float4((pixel>>shift)&255)/255.0;
        precise float4 diffuse=asfloat(dataIn.Load4(base+24));
        uint4 src=uint4(saturate(2*(sampleColor*diffuse))*255.0+0.5);
        #ifdef SCALE_ALPHA
        dest=(dest*src.w+127u)/255u;
#else
        dest=min(255u,dest+(src*src.w+127u)/255u);
#endif
 #endif
    }
    result.Store(index,(dest.w<<24)|(dest.x<<16)|(dest.y<<8)|dest.z);
})";
#ifdef TA_AY8
        if constexpr (AY8) shader=
#include "ay8_shader.inc"
        ;
#endif
        if constexpr(Feedback)shader=R"(
ByteAddressBuffer dataIn:register(t0);
RWByteAddressBuffer result:register(u0);
cbuffer Parameters:register(b0){uint count;}
[numthreads(8,8,1)]
void reduce(uint3 id:SV_DispatchThreadID){
    uint2 pos=id.xy;
    uint times=0;bool cleared=false;
    // Follow the last writer of each sampled texel. The collector admits
    // only exact 2:1 rectangles or a zero fill, both with inclusive edges.
    for(int i=int(count)-3;i>=0;i-=3){
        uint base=256*256*4+i*40;
        uint4 rect=uint4(asfloat(dataIn.Load4(base)));
        uint2 rel=pos-rect.xy;
        if(any(rel>=rect.z))continue;
        uint diag=rel.x+rel.y+1;
        if(rect.w ? diag<rect.z : diag>rect.z)continue;
        if(!dataIn.Load(base+24)){cleared=true;break;}
        pos=uint2(asfloat(dataIn.Load2(base+16)))+2*rel+1;
        ++times;
    }
    uint c=cleared?0:dataIn.Load(4*(pos.y*256+pos.x));
    uint4 shifts=uint4(0,8,16,24);
    uint4 d=(c>>shifts)&255;
    for(uint k=0;k<times;++k){
        d.rgb=(d.rgb*254+127)/255;
        d.a=255;
    }
    result.Store(4*(id.y*256+id.x),d.x|(d.y<<8)|(d.z<<16)|(d.w<<24));
})";
        static_assert(sizeof(PgraphProjectiveVertex)==40 &&
            offsetof(PgraphProjectiveVertex,uv)==16 && offsetof(PgraphProjectiveVertex,diffuse)==24);
        D3D12_ROOT_PARAMETER args[4]{};
        args[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        args[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        args[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[2].Constants={0,0,1};
        args[3].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        args[3].Descriptor.ShaderRegister=1;
        D3D12_ROOT_SIGNATURE_DESC desc{Ping?4u:3u,args};
        ComPtr<ID3DBlob> sig,cs,errors;
        check(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&sig,nullptr));
        check(ctx.device->CreateRootSignature(0,sig->GetBufferPointer(),sig->GetBufferSize(),IID_PPV_ARGS(&root)));
        D3D_SHADER_MACRO macros[]={{"FLAT","1"},{"SRC_W",Ping?"256":"640"},{"SRC_H",Ping?"256":"480"},{"INPUT_WIDTH",Pitched?"640":"608"},{Scale?"SCALE_ALPHA":nullptr,"1"},{nullptr,nullptr}};
        HRESULT hr=D3DCompile(shader,strlen(shader),nullptr,Flat?macros:macros+1,nullptr,"reduce","cs_5_0",
                              D3DCOMPILE_IEEE_STRICTNESS,0,&cs,&errors);
        if (FAILED(hr) && errors) fprintf(stderr,"%s",(const char*)errors->GetBufferPointer());
        check(hr);
        D3D12_COMPUTE_PIPELINE_STATE_DESC p{};
        p.pRootSignature=root.Get();
        p.CS={cs->GetBufferPointer(),cs->GetBufferSize()};
        check(ctx.device->CreateComputePipelineState(&p,IID_PPV_ARGS(&pipeline)));
        input=ctx.buffer(sourceBytes+targetBytes+maxVertices*sizeof(PgraphProjectiveVertex));
        readback=ctx.buffer(targetBytes,true);
        D3D12_RESOURCE_DESC buffer{D3D12_RESOURCE_DIMENSION_BUFFER,0,targetBytes,1,1,1,
            DXGI_FORMAT_UNKNOWN,{1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
        result=ctx.allocate(buffer,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
    }

    double run(Context& ctx,const PgraphProjectiveDraw& d,const PgraphProjectiveVertex* vertices,
               const BYTE* source,UINT* dest,ReductionSource* prior=nullptr) {
        if constexpr (!AY8) if (d.width!=width || d.height!=height || d.left!=(Flat?32:0) || d.top!=(Flat?16:0) || d.right!=width || d.bottom!=height ||
            (!Flat && !Feedback && (d.texture_width!=(Ping?256:640) || d.texture_height!=(Ping?256:480) || d.texture_bytes!=sourceBytes)) ||
            !d.vertex_count || d.vertex_count>maxVertices || d.vertex_count%3)
            throw std::runtime_error("Invalid reduction span");
        bool reuse=false;
        if constexpr(Ping)reuse=prior && prior->matches(source);
        if constexpr(Ping || Scale){
            if(prior && !prior->gpu){
                auto spare=ctx.allocate(result->GetDesc(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
                prior->mirror=ctx.buffer(targetBytes,true);
                prior->gpu=std::move(spare);
            }
        }
        BYTE* ptr;
        check(input->Map(0,nullptr,reinterpret_cast<void**>(&ptr)));
        if constexpr (!Flat && !Feedback) if(!reuse) memcpy(ptr,source,sourceBytes);
        memcpy(ptr+sourceBytes,dest,targetBytes);
        if constexpr (!AY8) memcpy(ptr+sourceBytes+targetBytes,vertices,d.vertex_count*sizeof(*vertices));
        input->Unmap(0,nullptr);
        check(ctx.allocator->Reset());
        auto list=ctx.list.Get();
        check(list->Reset(ctx.allocator.Get(),pipeline.Get()));
        list->SetComputeRootSignature(root.Get());
        list->SetComputeRootShaderResourceView(0,input->GetGPUVirtualAddress());
        list->SetComputeRootUnorderedAccessView(1,result->GetGPUVirtualAddress());
        if constexpr(Ping)list->SetComputeRootShaderResourceView(3,
            (reuse?prior->gpu:input)->GetGPUVirtualAddress());
        list->SetComputeRoot32BitConstant(2,d.vertex_count,0);
        // Buffer promotes from COMMON and decays after this fenced submission.
        list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0);
        list->Dispatch(width/8,height/8,1);
        list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,1);
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition={result.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&barrier);
        list->CopyResource(readback.Get(),result.Get());
        list->ResolveQueryData(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,ctx.ticks.Get(),0);
        ctx.submit();
        check(readback->Map(0,nullptr,reinterpret_cast<void**>(&ptr)));
        memcpy(dest,ptr,targetBytes);
        readback->Unmap(0,nullptr);
        UINT64* times;
        check(ctx.ticks->Map(0,nullptr,reinterpret_cast<void**>(&times)));
        UINT64 elapsed=times[1]-times[0];
        ctx.ticks->Unmap(0,nullptr);
        if constexpr(Ping || Scale){
            if(prior){
                result.Swap(prior->gpu);
                readback.Swap(prior->mirror);
                prior->valid=true;
            }
        }
        return 1e6*double(elapsed)/ctx.frequency;
    }
};
