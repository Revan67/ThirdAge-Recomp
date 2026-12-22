#pragma once
// Conservative early-Z for the two full-screen projective forest passes.
// One word per 32 pixels. Near ties return to the exact CPU comparison.
struct DepthMask {
    static constexpr UINT sourceBytes=640*464*4, targetBytes=20*464*4;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pipeline;
    Resource input, result, readback;
    explicit DepthMask(Context& ctx) {
#ifdef TA_STEADY
        const char* shader=R"(
ByteAddressBuffer zeta : register(t0);
RWByteAddressBuffer result : register(u0);
cbuffer Parameters : register(b0) { float4 a,b,c; }
[numthreads(32,1,1)]
void reject(uint3 id:SV_DispatchThreadID) {
    uint word = id.x;
    if(word>=20) return;
    uint bits=0;
    [unroll] for(uint i=0;i<32;i++) {
        uint old=zeta.Load((id.y*640+word*32+i)*4)>>8;
        if(old<=uint(b.w)) bits|=1u<<i;
    }
    result.Store((id.y*20+word)*4,bits);
})";
#else
        const char* shader=R"(
ByteAddressBuffer zeta : register(t0);
RWByteAddressBuffer result : register(u0);
cbuffer Parameters : register(b0) { float4 a,b,c; }
groupshared uint mask;
[numthreads(32,1,1)]
void reject(uint3 id:SV_DispatchThreadID,uint lane:SV_GroupIndex) {
    if (!lane) mask=0;
    GroupMemoryBarrierWithGroupSync();
    precise float2 p=float2(id.xy)+0.5;
    precise float w0=(b.x-a.x)*(p.y-a.y)-(b.y-a.y)*(p.x-a.x);
    precise float w1=(c.x-b.x)*(p.y-b.y)-(c.y-b.y)*(p.x-b.x);
    precise float w2=(a.x-c.x)*(p.y-c.y)-(a.y-c.y)*(p.x-c.x);
    precise float z=(w1*a.z+w2*b.z+w0*c.z)/a.w;
    uint old=zeta.Load((id.y*640+id.x)*4)>>8;
    // Include both sides of shared edges. CPU resolves coverage and ties.
    if ((min(w0,min(w1,w2))>=-1 || max(w0,max(w1,w2))<=1) && !(z+2 < old))
        InterlockedOr(mask,1u<<lane);
    GroupMemoryBarrierWithGroupSync();
    if (!lane) result.Store((id.y*20+id.x/32)*4,mask);
})";
#endif
        D3D12_ROOT_PARAMETER args[3]{};
        args[0].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        args[1].ParameterType=D3D12_ROOT_PARAMETER_TYPE_UAV;
        args[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[2].Constants={0,0,12};
        D3D12_ROOT_SIGNATURE_DESC desc{3,args};
        ComPtr<ID3DBlob> sig,cs,errors;
        check(D3D12SerializeRootSignature(&desc,D3D_ROOT_SIGNATURE_VERSION_1,&sig,nullptr));
        check(ctx.device->CreateRootSignature(0,sig->GetBufferPointer(),sig->GetBufferSize(),IID_PPV_ARGS(&root)));
        HRESULT hr=D3DCompile(shader,strlen(shader),nullptr,nullptr,nullptr,"reject","cs_5_0",
                              D3DCOMPILE_IEEE_STRICTNESS,0,&cs,&errors);
        if (FAILED(hr) && errors) fprintf(stderr,"%s",(const char*)errors->GetBufferPointer());
        check(hr);
        D3D12_COMPUTE_PIPELINE_STATE_DESC p{};
        p.pRootSignature=root.Get();
        p.CS={cs->GetBufferPointer(),cs->GetBufferSize()};
        check(ctx.device->CreateComputePipelineState(&p,IID_PPV_ARGS(&pipeline)));
        input=ctx.buffer(sourceBytes);
        readback=ctx.buffer(targetBytes,true);
        D3D12_RESOURCE_DESC buffer{D3D12_RESOURCE_DIMENSION_BUFFER,0,targetBytes,1,1,1,
            DXGI_FORMAT_UNKNOWN,{1,0},D3D12_TEXTURE_LAYOUT_ROW_MAJOR,D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS};
        result=ctx.allocate(buffer,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
    }

    void run(Context& ctx, const void* z, const float* args, void* dest) {
        BYTE* ptr;
        check(input->Map(0,nullptr,reinterpret_cast<void**>(&ptr)));
        memcpy(ptr,z,sourceBytes);
        input->Unmap(0,nullptr);
        check(ctx.allocator->Reset());
        auto list=ctx.list.Get();
        check(list->Reset(ctx.allocator.Get(),pipeline.Get()));
        list->SetComputeRootSignature(root.Get());
        list->SetComputeRootShaderResourceView(0,input->GetGPUVirtualAddress());
        list->SetComputeRootUnorderedAccessView(1,result->GetGPUVirtualAddress());
        list->SetComputeRoot32BitConstants(2,12,args,0);
        // Buffer promotes from COMMON and decays after this fenced submission.

#ifdef TA_STEADY
        list->Dispatch(1,464,1);
#else
        list->Dispatch(20,464,1);
#endif

        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition={result.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
            D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
        list->ResourceBarrier(1,&barrier);
        list->CopyResource(readback.Get(),result.Get());

        ctx.submit();
        check(readback->Map(0,nullptr,reinterpret_cast<void**>(&ptr)));
        memcpy(dest,ptr,targetBytes);
        readback->Unmap(0,nullptr);
    }
};
#ifdef TA_STEADY
static DepthMask& depth_pool(Context& ctx) {
    static DepthMask instance(ctx);
    return instance;
}
#endif
extern "C" int forest_depth_mask(const void* z,const float* args,void* dest) {
    try {
        auto& ctx=forest_context();
#ifdef TA_STEADY
        auto& gpu=depth_pool(ctx);
#else
        static DepthMask gpu(ctx);
#endif
        gpu.run(ctx,z,args,dest);
        return 1;
    } catch (...) { return 0; }
}
