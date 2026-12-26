#ifndef TA_CHAIN
#define TA_CHAIN 0
#endif
// Offscreen, single-sample NV2A projective triangle replay.
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <emmintrin.h>
#ifdef TA_WIDE_DEPTH
#include <immintrin.h>
static bool wideDepthAvailable(){
    static const bool supported=IsProcessorFeaturePresent(PF_AVX2_INSTRUCTIONS_AVAILABLE)!=FALSE;
    return supported;
}
// Keep AVX2 local to this kernel. Each iteration covers one cache line.
// Input and output strides are bytes. Never touch the row padding.
template<bool unpackZ>
static __declspec(noinline) void wideDepthPlane(BYTE* dst, UINT dp, const BYTE* src,
                                              UINT sp, UINT bytes, UINT height){
    const auto mask=_mm256_set1_epi32(255);
    for(UINT y=0;y<height;++y){
        for(UINT x=0;x<bytes;x+=64){
            for(UINT k=0;k<64;k+=32){
                auto out=reinterpret_cast<__m256i*>(dst+x+k);
                auto v=_mm256_loadu_si256(reinterpret_cast<const __m256i*>(src+x+k));
                if constexpr(unpackZ){
                    auto old=_mm256_loadu_si256(out);
                    v=_mm256_blendv_epi8(_mm256_slli_epi32(v,8),old,mask);
                }else v=_mm256_srli_epi32(v,8);
                _mm256_storeu_si256(out,v);
            }
        }
        dst+=dp;
        src+=sp;
    }
    _mm256_zeroupper();
}
#endif
#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>
#include <wrl/client.h>
#include <fstream>
#include <iostream>
#include <vector>
#include <stdexcept>
#include <cmath>
#include "nv2a_pgraph_d3d11_projective.h"
#include "projective_shader.inc"
#include <string>

using Microsoft::WRL::ComPtr;
using Resource = ComPtr<ID3D12Resource>;

void check(HRESULT hr) {
    if (FAILED(hr)) throw hr;
}

#ifdef TA_LIVE_VP
#include "live_vp.h"
static bool liveEnabled;
#ifdef TA_PACK_FIXED
#include "pack_fixed.hpp"
#endif
#ifdef TA_STAGE_COST
static unsigned replayStage;
#endif
#endif
#ifdef TA_AY8
extern "C" void resolve_pending_release(void);
#endif
struct Context {
#ifdef TA_LIVE_VP
    ComPtr<ID3D12PipelineState> liveOpaque, liveBlend;
    Resource raw,indices;
#ifdef TA_FIXED_GPU
#if defined(TA_FAST_CLIP) && defined(TA_VERIFY_ASYNC)
    ComPtr<ID3D12PipelineState> refLiveO,refLiveB,refFixedO,refFixedB;
    void swapClip(){
        liveOpaque.Swap(refLiveO);liveBlend.Swap(refLiveB);
        fixedOpaque.Swap(refFixedO);fixedBlend.Swap(refFixedB);
    }
#endif
    ComPtr<ID3D12PipelineState> fixedOpaque,fixedBlend,insideOpaque,insideBlend;
#endif
#ifdef TA_PROFILE_RCP
    ComPtr<ID3D12PipelineState> priorOpaque,priorBlend;
#endif
#endif
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
#ifdef TA_INTEGER_FOG
    // One fixed compute program per device context. Per-pass data stays in FogPass.
    ComPtr<ID3D12RootSignature> fogRoot;
    ComPtr<ID3D12PipelineState> fogPipeline;
#endif
    ComPtr<ID3D12PipelineState> pipeline, cameraDepth, blendWrite, blendRead, blendAddRead, particleAdd, particleAlpha, particleConstant, screenAlpha, screenAdd;
    ComPtr<ID3D12DescriptorHeap> srv, rtv, dsv;
    UINT64 serial = 0, stageTicks=0, unpackTicks=0;
    UINT64 frequency = 0;
#ifdef TA_DRAW_COST
    unsigned measured=0,ordinal=0,tri[4],calls,mat,shape,flags,groups;
    void reportGroup(UINT64* t){
        if(measured<2700) return;
        double us=1e6/frequency;
        fprintf(stderr,"[draw-cost] %u %u %u %u %u %u %u %u %u %u %u %.2f %.2f %.2f\n",
            measured+1,ordinal++,flags,shape,mat,groups,calls,tri[0],tri[1],tri[2],tri[3],
            us*(t[0]-t[2]),us*(t[1]-t[0]),us*(t[3]-t[1]));
    }
#endif
    ComPtr<ID3D12QueryHeap> timestamps;
    Resource ticks;
#ifdef TA_SCHEDULE_COST
    UINT clockFlip=0;
    UINT64 markSerial=0,gpuAnchor=0,cpuAnchor=0;
    LARGE_INTEGER copyAt{},drawAt{},cpuHz{};
    bool splitCost=false;
    const bool hostSlowOnly=getenv("TA_SLOW_SCHEDULE")!=nullptr;
    void clockFrame(){
        if(++clockFlip>=2700 && (clockFlip==2700 || !(clockFlip%32))){
            QueryPerformanceFrequency(&cpuHz);
            check(queue->GetClockCalibration(&gpuAnchor,&cpuAnchor));
        }
    }
    void clockResult(LARGE_INTEGER begin,LARGE_INTEGER end,bool waited){
        if(clockFlip<2700 || markSerial!=serial) return;
        if(hostSlowOnly && end.QuadPart-begin.QuadPart<cpuHz.QuadPart/500) return;
        if(hostSlowOnly) fprintf(stderr,"[wait-qpc] %lld %lld %llu\n",begin.QuadPart,end.QuadPart,serial);
        UINT64 *q;
        check(ticks->Map(0,nullptr,reinterpret_cast<void**>(&q)));
        const double cpu=1e6/cpuHz.QuadPart,gpu=1e6/frequency;
        auto stamp=[&](UINT i){ return double(INT64(q[i])-INT64(gpuAnchor))*gpu; };
        auto host=[&](LARGE_INTEGER t){return double(t.QuadPart-INT64(cpuAnchor))*cpu;};
        // Includes resolution, queue signal and host wake. Not pure scheduler latency.
        fprintf(stderr,"[sched] %u %u %u %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f %.2f\n",
            clockFlip+1,unsigned(splitCost),unsigned(waited),
            stamp(2)-host(splitCost?copyAt:drawAt),stamp(4)-stamp(2),stamp(5)-stamp(4),
            stamp(0)-stamp(5),stamp(1)-stamp(0),stamp(3)-stamp(1),
            host(end)-stamp(3),host(end)-host(begin),host(begin)-host(drawAt));
        ticks->Unmap(0,nullptr);
    }
#endif

    ComPtr<ID3D12DescriptorHeap> heap(D3D12_DESCRIPTOR_HEAP_TYPE type) {
        D3D12_DESCRIPTOR_HEAP_DESC desc{type, type==D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV ? 24u : 1u};
        if (type == D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV)
            desc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
        ComPtr<ID3D12DescriptorHeap> result;
        check(device->CreateDescriptorHeap(&desc, IID_PPV_ARGS(&result)));
        return result;
    }

    Context() {
        ComPtr<IDXGIFactory4> factory;
        check(CreateDXGIFactory1(IID_PPV_ARGS(&factory)));
        ComPtr<IDXGIAdapter1> adapter;
        for (UINT i = 0; ; ++i) {
            check(factory->EnumAdapters1(i, adapter.ReleaseAndGetAddressOf()));
            DXGI_ADAPTER_DESC1 info{};
            check(adapter->GetDesc1(&info));
            if (info.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
            if (SUCCEEDED(D3D12CreateDevice(adapter.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device)))) {
                std::wcerr << info.Description << L"\n";
                break;
            }
        }
        D3D12_COMMAND_QUEUE_DESC queueDesc{};
        check(device->CreateCommandQueue(&queueDesc, IID_PPV_ARGS(&queue)));
        check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(&allocator)));
        check(device->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, allocator.Get(),
                                        nullptr, IID_PPV_ARGS(&list)));
        check(list->Close());
        check(device->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(&fence)));
        srv = heap(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
        rtv = heap(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);
        dsv = heap(D3D12_DESCRIPTOR_HEAP_TYPE_DSV);
        makePipeline();
        check(queue->GetTimestampFrequency(&frequency));
        D3D12_QUERY_HEAP_DESC queries{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 6};
        check(device->CreateQueryHeap(&queries, IID_PPV_ARGS(&timestamps)));
        ticks = buffer(6*sizeof(UINT64), true);
    }

    void makePipeline() {
        D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1};
        D3D12_ROOT_PARAMETER args[3]{};
        args[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[0].Constants = {0, 0, 28};
        args[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        args[1].DescriptorTable = {1, &range};
        args[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
#ifdef TA_LIVE_VP
        args[2].ParameterType=D3D12_ROOT_PARAMETER_TYPE_SRV;
        args[2].Descriptor.ShaderRegister=1;
        args[2].ShaderVisibility=D3D12_SHADER_VISIBILITY_VERTEX;
#endif
        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        // Point mode uses Texture2D.Load. Sample is the filtered BC1 path.
        sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        sampler.MaxAnisotropy = 1;
        sampler.MaxLOD = 15;
        D3D12_ROOT_SIGNATURE_DESC desc{2, args, 1, &sampler,
            D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT
#ifdef TA_CHECK_VP
            | D3D12_ROOT_SIGNATURE_FLAG_ALLOW_STREAM_OUTPUT
#endif
            };
#ifdef TA_LIVE_VP
        desc.NumParameters=3;
#endif
        ComPtr<ID3DBlob> signature, vs, ps;
        check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, nullptr));
        check(device->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(),
                                          IID_PPV_ARGS(&root)));
        std::string shader(projective_shader);
        auto patch=[&](const std::string& key,const char* value) {
            shader.replace(shader.find(key),key.size(),value);
        };
        patch("uint linearFilter;", "uint linearFilter; float bias; uint firstMip; uint lastMip; uint flatPass; float3 pad; float4 v0; float4 v1; float4 v2;");
#ifdef TA_TRANSLATED_RC
        // Screen draws do not use the depth path's exact combiner guard.
        shader.insert(0,
#include "translated_rc.inc"
        );
        patch("saturate(2 * texel * p.color)",
              "(flatPass ? saturate(2 * texel * p.color) : nvRC(texel,p.color))");
#endif
        // Preserve software point addressing at integer texel boundaries.
        patch("float4 sampled;",R"(
            float4 sampled;
            if (flatPass) {
                precise float2 a=v0.xy, b=v1.xy, c=v2.xy, q=p.p.xy;
                precise float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
                precise float wa=(c.x-b.x)*(q.y-b.y)-(c.y-b.y)*(q.x-b.x);
                precise float wb=(a.x-c.x)*(q.y-c.y)-(a.y-c.y)*(q.x-c.x);
                precise float wc=(b.x-a.x)*(q.y-a.y)-(b.y-a.y)*(q.x-a.x);
                precise float2 numerator=wa*v0.zw+wb*v1.zw+wc*v2.zw;
                precise float2 coord=numerator/area;
                // A reciprocal multiply may land just below an exact integer.
                // Snap only if the integer reconstructs the numerator exactly.
                precise float2 nearest=round(coord);
                precise float2 checkUV=nearest*area;
                p.uv=float2(checkUV.x==numerator.x ? nearest.x : coord.x,
                            checkUV.y==numerator.y ? nearest.y : coord.y);
            })");
        patch("sampled = material.Sample(filterState, p.uv);",R"(
        {
            float2 weighted=p.uv*p.p.w;
            float2 dx=(ddx(weighted)-p.uv*ddx(p.p.w))*extent/p.p.w;
            float2 dy=(ddy(weighted)-p.uv*ddy(p.p.w))*extent/p.p.w;
            float rho=max(dot(dx,dx),dot(dy,dy));
            float lod=rho>0 ? 0.5*log2(rho)+bias : 0;
            float2 tc=all(addressMode==3) && lastMip==0 ? clamp(p.uv,0.5/extent,1-0.5/extent) : p.uv;
            sampled=material.SampleLevel(filterState,tc,clamp(lod,float(firstMip),float(lastMip)));
        })");
#ifdef TA_CAMERA_BLEND
        // Bits above the 8-bit guest reference select the captured combiner.
        patch("saturate(2 * texel * p.color)",
          "(alphaRef==256 ? float4(texel.rgb,texel.a*p.color.a) : alphaRef==512 ? float4(texel.rgb*p.color.rgb,saturate(2*texel.a*p.color.a)) : saturate(2*texel*p.color))");
        patch("a > alphaRef", "a > (alphaRef & 255)");
#ifdef TA_COMBAT_EFFECTS
        patch("saturate(2*texel*p.color)", "((alphaRef>>8)==5 ? float4(saturate(2*texel.rgb*p.color.rgb),texel.a*p.color.a) : saturate(2*texel*p.color))");
        patch("a >= alphaRef", "a >= (alphaRef & 255)");
#endif
#endif
        check(D3DCompile(shader.data(), shader.size(), nullptr, nullptr, nullptr,
                         "vs", "vs_5_0", 0, 0, &vs, nullptr));
        check(D3DCompile(shader.data(), shader.size(), nullptr, nullptr, nullptr,
                         "ps", "ps_5_0", 0, 0, &ps, nullptr));
        D3D12_INPUT_ELEMENT_DESC layout[] = {
            {"POSITION", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 0},
            {"TEXCOORD", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 16},
            {"COLOR", 0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 24}};
        D3D12_GRAPHICS_PIPELINE_STATE_DESC p{};
        p.pRootSignature = root.Get();
        p.VS = {vs->GetBufferPointer(), vs->GetBufferSize()};
        p.PS = {ps->GetBufferPointer(), ps->GetBufferSize()};
        p.InputLayout = {layout, 3};
        p.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
        p.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
        p.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
        p.RasterizerState.DepthClipEnable = TRUE;
        p.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;
        p.DepthStencilState.DepthEnable = TRUE;
        p.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
        p.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_GREATER_EQUAL;
        p.NumRenderTargets = 1;
        p.RTVFormats[0] = DXGI_FORMAT_B8G8R8A8_UNORM;
        p.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;
        p.SampleMask = UINT_MAX;
        p.SampleDesc.Count = 1;
        check(device->CreateGraphicsPipelineState(&p, IID_PPV_ARGS(&pipeline)));
        auto& rt=p.BlendState.RenderTarget[0];
        rt.BlendEnable=TRUE;
        rt.SrcBlend=rt.SrcBlendAlpha=D3D12_BLEND_SRC_ALPHA;
        rt.DestBlend=rt.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        rt.BlendOp=rt.BlendOpAlpha=D3D12_BLEND_OP_ADD;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&blendWrite)));
#ifdef TA_CAMERA_Z
        // Reconstruct guest depth from the unsnapped triangle in pixel space.
        // Use the spare triangle constants also used by the screen path.
        {
            auto original=shader;
            shader.insert(0,
#include "guest_divide.inc"
            );
            patch("float4 ps(P p) : SV_TARGET {",R"(
            float4 ps(P p, out float depthOut : SV_Depth) : SV_TARGET { {
                precise float2 a=v0.xy,b=v1.xy,c=v2.xy,q=p.p.xy;
                precise float area=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
                precise float wa=(c.x-b.x)*(q.y-b.y)-(c.y-b.y)*(q.x-b.x);
                precise float wb=(a.x-c.x)*(q.y-c.y)-(a.y-c.y)*(q.x-c.x);
                precise float wc=(b.x-a.x)*(q.y-a.y)-(b.y-a.y)*(q.x-a.x);
                precise float z=guestDivide(wa*v0.z+wb*v1.z+wc*v2.z,area);
                if(z<0 || z>16777215 || area==0) discard;
                uint guestZ=uint(z)+uint(frac(z)>=0.5);
                depthOut=guestDivide(float(guestZ),16777215.0); }
            )");
            ComPtr<ID3DBlob> shaderZ,errors;
            auto hr=D3DCompile(shader.data(),shader.size(),nullptr,nullptr,nullptr,
                               "ps","ps_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&shaderZ,&errors);
            if(FAILED(hr) && errors) fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
            check(hr);
            auto desc=p;
            desc.PS={shaderZ->GetBufferPointer(),shaderZ->GetBufferSize()};
            check(device->CreateGraphicsPipelineState(&desc,IID_PPV_ARGS(&cameraDepth)));
            shader=original;
        }
#endif
#ifdef TA_LIVE_VP
        std::string translated=shader+
#ifdef TA_CHECK_VP
        "\n#define TA_CHECK_VP 1\n"
#endif
#ifdef TA_FIXED_GPU
        "\n#define TA_FIXED_GPU 1\n"
#endif
#include "live_shader.inc"
        ;
#ifdef TA_PROFILE_RCP
        for(int prior=0;prior<=1;++prior){
            if(prior){
                auto pos=translated.find("float roundedRcp(");
                if(pos==std::string::npos) throw std::runtime_error("Missing reciprocal");
                translated.insert(translated.find('}',pos)+1,"\n#define roundedRcp(x) (1.0/(x))\n");
            }
#endif
        ComPtr<ID3DBlob> bytecode,errors;
        auto hr=D3DCompile(translated.data(),translated.size(),nullptr,nullptr,nullptr,
            "liveVS","vs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&bytecode,&errors);
        if(FAILED(hr)&&errors) fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
        check(hr);
        ComPtr<ID3DBlob> gs;
        errors.Reset();
        hr=D3DCompile(translated.data(),translated.size(),nullptr,nullptr,nullptr,
            "liveGS","gs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&gs,&errors);
        if(FAILED(hr)&&errors) fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
        check(hr);
        auto variant=p;
        variant.GS={gs->GetBufferPointer(),gs->GetBufferSize()};
        variant.VS={bytecode->GetBufferPointer(),bytecode->GetBufferSize()};
        variant.InputLayout={};
#ifdef TA_CHECK_VP
        D3D12_SO_DECLARATION_ENTRY entries[]={{0,"SV_POSITION",0,0,4,0},
            {0,"SNAP",0,0,4,0},{0,"SNAP",1,0,4,0},{0,"SNAP",2,0,2,0}};
        UINT stride=56;
        variant.StreamOutput={entries,4,&stride,1,0};
#endif
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&liveBlend)));
        variant.BlendState.RenderTarget[0].BlendEnable=FALSE;
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&liveOpaque)));
#ifdef TA_PROFILE_RCP
            if(!prior){
                priorOpaque.Swap(liveOpaque);
                priorBlend.Swap(liveBlend);
            }
        }
        priorOpaque.Swap(liveOpaque);
        priorBlend.Swap(liveBlend);
#endif
#ifdef TA_FIXED_GPU
        bytecode.Reset(); errors.Reset();
        hr=D3DCompile(translated.data(),translated.size(),nullptr,nullptr,nullptr,
            "fixedVS","vs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&bytecode,&errors);
        if(FAILED(hr)&&errors) fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
        check(hr);
        variant.VS={bytecode->GetBufferPointer(),bytecode->GetBufferSize()};
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&fixedOpaque)));
        variant.BlendState.RenderTarget[0].BlendEnable=TRUE;
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&fixedBlend)));
#if defined(TA_FAST_CLIP) && defined(TA_VERIFY_ASYNC)
        auto ref=translated;
        ref.erase(ref.find("#define TA_FAST_CLIP 1"),sizeof("#define TA_FAST_CLIP 1")-1);
        ComPtr<ID3DBlob> baseline;
        check(D3DCompile(ref.data(),ref.size(),nullptr,nullptr,nullptr,
            "liveGS","gs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&baseline,nullptr));
        auto old=variant;
        old.GS={baseline->GetBufferPointer(),baseline->GetBufferSize()};
        check(device->CreateGraphicsPipelineState(&old,IID_PPV_ARGS(&refFixedB)));
        old.BlendState.RenderTarget[0].BlendEnable=FALSE;
        check(device->CreateGraphicsPipelineState(&old,IID_PPV_ARGS(&refFixedO)));
        ComPtr<ID3DBlob> live;
        check(D3DCompile(ref.data(),ref.size(),nullptr,nullptr,nullptr,
            "liveVS","vs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&live,nullptr));
        old.VS={live->GetBufferPointer(),live->GetBufferSize()};
        check(device->CreateGraphicsPipelineState(&old,IID_PPV_ARGS(&refLiveO)));
        old.BlendState.RenderTarget[0].BlendEnable=TRUE;
        check(device->CreateGraphicsPipelineState(&old,IID_PPV_ARGS(&refLiveB)));
#endif
#ifdef TA_COMPACT_FIXED
        bytecode.Reset(); errors.Reset();
        hr=D3DCompile(translated.data(),translated.size(),nullptr,nullptr,nullptr,
            "insideVS","vs_5_0",D3DCOMPILE_IEEE_STRICTNESS,0,&bytecode,&errors);
        if(FAILED(hr)&&errors) fprintf(stderr,"%s",(char*)errors->GetBufferPointer());
        check(hr);
        variant.GS={};
        variant.VS={bytecode->GetBufferPointer(),bytecode->GetBufferSize()};
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&insideBlend)));
        variant.BlendState.RenderTarget[0].BlendEnable=FALSE;
        check(device->CreateGraphicsPipelineState(&variant,IID_PPV_ARGS(&insideOpaque)));
#endif
#endif
        raw=buffer(sizeof(liveStream.data));
        indices=buffer(sizeof(liveStream.indices));
#endif
        p.DepthStencilState.DepthWriteMask=D3D12_DEPTH_WRITE_MASK_ZERO;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&blendRead)));
        rt.DestBlend=rt.DestBlendAlpha=D3D12_BLEND_ONE;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&blendAddRead)));
        p.DepthStencilState.DepthFunc=D3D12_COMPARISON_FUNC_ALWAYS;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&particleAdd)));
        rt.SrcBlend=rt.SrcBlendAlpha=D3D12_BLEND_BLEND_FACTOR;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&particleConstant)));
        rt.SrcBlend=rt.SrcBlendAlpha=D3D12_BLEND_SRC_ALPHA;
        rt.DestBlend=rt.DestBlendAlpha=D3D12_BLEND_INV_SRC_ALPHA;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&particleAlpha)));
        p.DepthStencilState.DepthEnable=FALSE;
        p.DSVFormat=DXGI_FORMAT_UNKNOWN;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&screenAlpha)));
        rt.DestBlend=rt.DestBlendAlpha=D3D12_BLEND_ONE;
        check(device->CreateGraphicsPipelineState(&p,IID_PPV_ARGS(&screenAdd)));
    }

    Resource allocate(D3D12_RESOURCE_DESC desc, D3D12_HEAP_TYPE type, D3D12_RESOURCE_STATES state) {
        D3D12_HEAP_PROPERTIES props{type};
        Resource result;
        check(device->CreateCommittedResource(&props, D3D12_HEAP_FLAG_NONE, &desc, state,
                                             nullptr, IID_PPV_ARGS(&result)));
        return result;
    }

    Resource buffer(UINT64 bytes, bool readback = false) {
        D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_BUFFER, 0, bytes, 1, 1, 1,
            DXGI_FORMAT_UNKNOWN, {1,0}, D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
        return allocate(desc, readback ? D3D12_HEAP_TYPE_READBACK : D3D12_HEAP_TYPE_UPLOAD,
                        readback ? D3D12_RESOURCE_STATE_COPY_DEST : D3D12_RESOURCE_STATE_GENERIC_READ);
    }

#ifdef TA_STEADY
    UINT64 blocked=0, fenceTicks=0;
    HANDLE completion=nullptr;
#ifdef TA_EARLY_NOTIFY
    UINT64 notifyTicket=0;
    void armNotification(){
        if(notifyTicket || serial>=UINT64_MAX-1) throw std::runtime_error("Invalid notification order");
        if(!completion){
            completion=CreateEventW(nullptr,FALSE,FALSE,nullptr);
            if(!completion) throw HRESULT_FROM_WIN32(GetLastError());
        }
        check(fence->SetEventOnCompletion(serial+1,completion));
        notifyTicket=serial+1;
    }
#endif
    ~Context() { if(completion) CloseHandle(completion); }
#endif
#ifdef TA_ASYNC
    ComPtr<ID3D12CommandAllocator> transferAllocator;
    ComPtr<ID3D12GraphicsCommandList> transferList;
    UINT64 transferSerial=0;
#ifdef TA_EE_SUBMIT
    UINT64 copyCalls=0, foldedCalls=0;
    UINT lastEffect=UINT_MAX;
#endif
    void dispatchTransfers(ID3D12PipelineState* pso) {
        if(!transferAllocator){
            check(device->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT,IID_PPV_ARGS(&transferAllocator)));
            check(device->CreateCommandList(0,D3D12_COMMAND_LIST_TYPE_DIRECT,transferAllocator.Get(),nullptr,IID_PPV_ARGS(&transferList)));
            check(transferList->Close());
        }
        // The graphics list follows the copy list on the same direct queue.
        // Both allocators remain owned until the final fence retires.
        check(list->Close());
        ID3D12CommandList* uploads[]={list.Get()};
#ifdef TA_SCHEDULE_COST
        QueryPerformanceCounter(&copyAt);
#endif
        queue->ExecuteCommandLists(1,uploads);
#ifdef TA_EE_SUBMIT
        ++copyCalls;
#endif
        transferAllocator.Swap(allocator);
        transferList.Swap(list);
        check(allocator->Reset());
        check(list->Reset(allocator.Get(),pso));
        transferSerial=serial+1;
    }
#endif
    void submit(bool defer=false) {
        check(list->Close());
        ID3D12CommandList* commands[] = {list.Get()};
#ifdef TA_EARLY_NOTIFY
        armNotification();
#endif
#ifdef TA_SCHEDULE_COST
        QueryPerformanceCounter(&drawAt);
#endif
        queue->ExecuteCommandLists(1, commands);
        check(queue->Signal(fence.Get(), ++serial));
#ifdef TA_AY8
        resolve_pending_release();
#endif
#ifdef TA_STEADY
        if(!defer) finish();
    }
    void finish(){
        // The next CPU read depends on this signal. Do not spin on the queue.
        LARGE_INTEGER begin,end;
        QueryPerformanceCounter(&begin);
        UINT64 done=fence->GetCompletedValue();
#ifdef TA_SCHEDULE_COST
        bool waited=done<serial;
#endif
#ifdef TA_EARLY_NOTIFY
        // Consume exactly one auto-reset notification, even if GPU completion
        // preceded retirement. Never let a stale event satisfy the next ticket.
        if(notifyTicket!=serial) throw std::runtime_error("Missing notification ticket");
        blocked+=done<serial;
        if(WaitForSingleObject(completion,10000)!=WAIT_OBJECT_0)
            throw std::runtime_error("GPU notification wait failed");
        done=fence->GetCompletedValue();
        notifyTicket=0;
#else
        if(done<serial) {
            if(!completion) {
                completion=CreateEventW(nullptr,FALSE,FALSE,nullptr);
                if(!completion) throw HRESULT_FROM_WIN32(GetLastError());
            }
            ++blocked;
            check(fence->SetEventOnCompletion(serial, completion));
            if(WaitForSingleObject(completion,10000)!=WAIT_OBJECT_0)
                throw std::runtime_error("GPU fence wait failed");
            done=fence->GetCompletedValue();
        }
#endif
        QueryPerformanceCounter(&end);
        fenceTicks+=end.QuadPart-begin.QuadPart;
        if(done==UINT64_MAX || done<serial) {
            check(device->GetDeviceRemovedReason());
            throw std::runtime_error("Invalid fence completion");
        }
#ifdef TA_SCHEDULE_COST
        clockResult(begin,end,waited);
#endif
#else
        HANDLE event = CreateEventW(nullptr, FALSE, FALSE, nullptr);
        if (!event) throw HRESULT_FROM_WIN32(GetLastError());
        HRESULT hr = fence->SetEventOnCompletion(serial, event);
        DWORD wait = SUCCEEDED(hr) ? WaitForSingleObject(event, 10000) : WAIT_FAILED;
        CloseHandle(event);
        check(hr);
        check(device->GetDeviceRemovedReason());
        if (wait != WAIT_OBJECT_0) throw std::runtime_error("GPU fence wait failed");
#endif
    }
};

#ifdef TA_TARGET_WATCH
extern "C" void watch_publish(const unsigned*);
#endif
struct Surface {
    Resource image, upload, readback;
    D3D12_PLACED_SUBRESOURCE_FOOTPRINT footprint{};
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> layouts;
    std::vector<UINT> heights;
    std::vector<UINT64> strides;
    UINT rows;
    UINT64 rowBytes;
    D3D12_RESOURCE_STATES usage;

    Surface(Context& ctx, UINT w, UINT h, DXGI_FORMAT format, D3D12_RESOURCE_FLAGS flags,
            D3D12_RESOURCE_STATES state, UINT levels=1) : usage(state) {
        D3D12_RESOURCE_DESC desc{D3D12_RESOURCE_DIMENSION_TEXTURE2D, 0, w, h, 1, UINT16(levels), format,
                                 {1,0}, D3D12_TEXTURE_LAYOUT_UNKNOWN, flags};
        image = ctx.allocate(desc, D3D12_HEAP_TYPE_DEFAULT, D3D12_RESOURCE_STATE_COPY_DEST);
        UINT64 bytes;
        layouts.resize(levels); heights.resize(levels); strides.resize(levels);
        ctx.device->GetCopyableFootprints(&desc,0,levels,0,layouts.data(),heights.data(),strides.data(),&bytes);
        footprint=layouts.front(); rows=heights.front(); rowBytes=strides.front();
        upload = ctx.buffer(bytes);
        if (flags) readback = ctx.buffer(bytes, true);
    }

#ifdef TA_TRANSFER_CACHE
    // Mirrors the complete unpadded mip chain last sent to this SRV.
    // Never retain guest pointers or read write-combined upload memory.
    std::vector<BYTE> uploaded;
    BYTE* mappedUpload=nullptr;
#endif
    bool initialized = false;
#ifdef TA_RESIDENT_CHECK
#ifdef TA_PROVED_CLEAR
    bool priorFlip=false;
    // Only the recorded fixed guest layout is eligible. Never infer a
    // clear from a command alone. A later writer may have changed a pixel.
    bool clearVerified(Context& ctx,const UINT *guest,bool z,bool region){
        if(!priorFlip || !initialized || !published || rows!=464 || rowBytes!=2432) return false;
        const __m128i value=_mm_set1_epi32(z ? 0x7f : 0);
        for(UINT y=region?16:0;y<464;y++){
            auto row=guest+640*y;
            for(UINT x=region?32:0;x<608;x+=4){
                auto v=_mm_loadu_si128((const __m128i*)(row+x));
                if(_mm_movemask_epi8(_mm_cmpeq_epi32(v,value))!=65535) return false;
            }
        }
        published=false;
        reused=false;
        partial=region && !z;
        transition(ctx,D3D12_RESOURCE_STATE_COPY_SOURCE,usage);
        // The caller has proved all pixels visible to this draw. Queued
        // regions also restrict publication, including depth unpack.
        if(z){
            auto handle=ctx.dsv->GetCPUDescriptorHandleForHeapStart();
            ctx.device->CreateDepthStencilView(image.Get(),nullptr,handle);
            ctx.list->ClearDepthStencilView(handle,D3D12_CLEAR_FLAG_DEPTH,0.f,0,0,nullptr);
        }else{
            auto handle=ctx.rtv->GetCPUDescriptorHandleForHeapStart();
            ctx.device->CreateRenderTargetView(image.Get(),nullptr,handle);
            const float black[4]={};
            ctx.list->ClearRenderTargetView(handle,black,0,nullptr);
        }
        return true;
    }
#endif
    bool published=false;
    unsigned hits=0;
    bool reused=false;
    // Only the fixed forest scissor can leave the margins undefined.
    // Full consumers must re-upload after any partial publication.
    bool partial=false;
    bool matches(const void* input,UINT pitch,bool region) {
        BYTE *data;
        check(readback->Map(0,nullptr,reinterpret_cast<void**>(&data)));
        bool same=true;
        for(UINT y=region ? 16 : 0;y<rows && same;y++){
            auto src=data+y*footprint.Footprint.RowPitch;
            auto guest=static_cast<const BYTE*>(input)+y*pitch;
            same=region ? !memcmp(src+128,guest+128,576*4) : !memcmp(src,guest,rowBytes);
        }
        D3D12_RANGE none={0,0};
        readback->Unmap(0,&none);
        return same;
    }
#endif
    void initialize(Context& ctx, const void* input, UINT pitch=0, bool z24=false, bool region=false) {
#ifdef TA_RESIDENT_CHECK
        // Only unpack marks this resource as completed. Any intervening use
        // invalidates the proof, including passes omitting depth readback.
        bool valid=published && (!partial || region);
        partial=region;
        published=false;
        reused=false;
        // Reusing D24 failed color replay. Keep depth uploads mandatory.
        if(valid && !z24 && pitch==2560 && rowBytes==2432 && rows==464 && matches(input,pitch,region)){
            reused=true;
            ++hits;
            transition(ctx,D3D12_RESOURCE_STATE_COPY_SOURCE,usage);
            return;
        }
#endif
        if (initialized)
            transition(ctx, readback ? D3D12_RESOURCE_STATE_COPY_SOURCE : usage,
                       D3D12_RESOURCE_STATE_COPY_DEST);
        BYTE* data;
#ifdef TA_TRANSFER_CACHE
        if(!mappedUpload){
            D3D12_RANGE none={0,0};
            check(upload->Map(0,&none,reinterpret_cast<void**>(&mappedUpload)));
        }
        data=mappedUpload;
#else
        check(upload->Map(0, nullptr, reinterpret_cast<void**>(&data)));
#endif
        auto src=static_cast<const BYTE*>(input);
        for (UINT i=0;i<layouts.size();++i) {
            auto dst=data+layouts[i].Offset;
#ifdef TA_WIDE_DEPTH
            if(z24 && strides[i]==2432 && pitch==2560 && wideDepthAvailable()){
                wideDepthPlane<false>(dst, layouts[i].Footprint.RowPitch, src, pitch,
                                      2432, heights[i]);
                src+=size_t(pitch)*heights[i];
                continue;
            }
#endif
            for (UINT y=0;y<heights[i];++y) {
                if (z24) {
                    auto out=reinterpret_cast<UINT*>(dst);
                    auto in=reinterpret_cast<const UINT*>(src);
                    UINT x=0;
                    for(;x+4<=strides[i]/4;x+=4) {
                        auto v=_mm_loadu_si128((const __m128i*)(in+x));
                        _mm_storeu_si128((__m128i*)(out+x),_mm_srli_epi32(v,8));
                    }
                    for(;x<strides[i]/4;x++) out[x]=in[x]>>8;
                } else if(region){
                    if(y>=16) memcpy(dst+128,src+128,576*4);
                } else memcpy(dst,src,strides[i]);
                src+=pitch ? pitch : strides[i];
                dst+=layouts[i].Footprint.RowPitch;
            }
        }
#ifndef TA_TRANSFER_CACHE
        upload->Unmap(0, nullptr);
#endif
#ifdef TA_TARGET_REGIONS
        if(region) colorRegion(ctx,false);
        else
#endif
        for (UINT i=0;i<layouts.size();++i) transfer(ctx,upload.Get(),false,i);
        transition(ctx, D3D12_RESOURCE_STATE_COPY_DEST, usage);
        initialized = true;
    }

    void transition(Context& ctx, D3D12_RESOURCE_STATES before, D3D12_RESOURCE_STATES after) {
        D3D12_RESOURCE_BARRIER barrier{};
        barrier.Transition = {image.Get(), D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, before, after};
        ctx.list->ResourceBarrier(1, &barrier);
    }

    void transfer(Context& ctx, ID3D12Resource* buffer, bool download, UINT level=0) {
        D3D12_TEXTURE_COPY_LOCATION texture{image.Get(), D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        D3D12_TEXTURE_COPY_LOCATION linear{buffer, D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        texture.SubresourceIndex=level;
        linear.PlacedFootprint = layouts[level];
        ctx.list->CopyTextureRegion(download ? &linear : &texture, 0,0,0,
                                    download ? &texture : &linear, nullptr);
    }

#ifdef TA_TARGET_REGIONS
    bool clippedRead=false;
    void colorRegion(Context& ctx,bool download){
        D3D12_TEXTURE_COPY_LOCATION tex{image.Get(),D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        D3D12_TEXTURE_COPY_LOCATION cpu{download ? readback.Get() : upload.Get(),D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT};
        cpu.PlacedFootprint=footprint;
        D3D12_BOX box{32,16,0,608,464,1};
        ctx.list->CopyTextureRegion(download ? &cpu : &tex,32,16,0,download ? &tex : &cpu,&box);
    }
#endif
    void copyOut(Context& ctx) {
        transition(ctx, usage, D3D12_RESOURCE_STATE_COPY_SOURCE);
#ifdef TA_TARGET_REGIONS
        if(clippedRead && partial){colorRegion(ctx,true);return;}
#endif
        transfer(ctx, readback.Get(), true);
    }

    void unpack(UINT* output, UINT pitch=0, bool z24=false) {
#ifdef TA_RESIDENT_CHECK
        published=true;
#endif
        BYTE* data;
        check(readback->Map(0, nullptr, reinterpret_cast<void**>(&data)));
        UINT beginRow=0,limit=rows,offset=0;
#ifdef TA_TARGET_REGIONS
        if(clippedRead){beginRow=16;offset=32;clippedRead=false;}
#endif
#ifdef TA_WIDE_DEPTH
        if(z24 && pitch==2560 && rowBytes==2432 && (offset==0 || offset==32)
           && limit>=beginRow && wideDepthAvailable()){
            const UINT sp=footprint.Footprint.RowPitch;
            wideDepthPlane<true>(reinterpret_cast<BYTE*>(output+offset)+beginRow*pitch,
                                 pitch, data+beginRow*sp+offset*4, sp,
                                 rowBytes-offset*4, limit-beginRow);
        }else
#endif
        for (UINT y=beginRow; y<limit; ++y) {
            auto dst=output+y*(pitch ? pitch : rowBytes)/4+offset;
            auto src=reinterpret_cast<UINT*>(data+y*footprint.Footprint.RowPitch)+offset;
            if(z24) {
                UINT x=0;
                const auto stencil=_mm_set1_epi32(255);
                for(;x+4+offset<=rowBytes/4;x+=4) {
                    auto z=_mm_loadu_si128((const __m128i*)(src+x));
                    auto s=_mm_loadu_si128((const __m128i*)(dst+x));
                    _mm_storeu_si128((__m128i*)(dst+x),_mm_or_si128(
                        _mm_slli_epi32(z,8),_mm_and_si128(s,stencil)));
                }
                for(;x+offset<rowBytes/4;x++) dst[x]=(src[x]<<8)|(dst[x]&255);
            } else memcpy(dst,src,rowBytes-4*offset);
        }
        readback->Unmap(0, nullptr);
#ifdef TA_TARGET_WATCH
        if(pitch==2560 && rows==464 && rowBytes==2432) watch_publish(output);
#endif
    }
};

// Fixed dimensions and vertex capacity. Refill only after the previous fence completes.
struct BatchResources {
    Surface target, depthTarget;
    DXGI_FORMAT defaultFormat;
    // Reuse independent texture uploads after the previous submission's fence.
    std::vector<Surface> textures;
    Resource vb;
    UINT capacity;
    BatchResources(Context& ctx, const PgraphProjectiveDraw& d, DXGI_FORMAT format=DXGI_FORMAT_BC1_UNORM)
        : target(ctx, d.width, d.height, DXGI_FORMAT_B8G8R8A8_UNORM,
                 D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET, D3D12_RESOURCE_STATE_RENDER_TARGET),
          depthTarget(ctx, d.width, d.height, DXGI_FORMAT_D24_UNORM_S8_UINT,
                      D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL, D3D12_RESOURCE_STATE_DEPTH_WRITE),
          defaultFormat(format),
          vb(ctx.buffer(d.vertex_count * sizeof(PgraphProjectiveVertex))), capacity(d.vertex_count) {}
};

#if TA_CHAIN >= 2
void chain_flat(Context&,Surface&,ID3D12Resource*,UINT,UINT);
void finish_flat(UINT*);
#endif
#ifdef TA_ASYNC
#include "async_retire.hpp"
#endif
#ifdef TA_INTEGER_FOG
#include "fog_pass.hpp"
#endif
double draw(Context& ctx, BatchResources& resources, const PgraphProjectiveDraw& d, const PgraphProjectiveVertex* vertices,
          const BYTE* texture, UINT* color, UINT* depth,
          const std::vector<UINT>& counts, const BYTE* const* textures=nullptr,
          UINT materials=1, const UINT* slots=nullptr, float bias=0, bool blend=false, bool additive=false,
          const PgraphProjectiveDraw* states=nullptr, const float* biases=nullptr, UINT bc3Mask=0, UINT blendMask=0, UINT tail=0, bool verifyDepth=false, int factor=-1, bool packSync=false, Surface* residentColor=nullptr, Surface* residentDepth=nullptr) {
    if (!materials || materials>24 || ((bc3Mask|blendMask)>>materials) || (blendMask && (!states || !slots || !depth || !d.depth_write || (blendMask&bc3Mask))) ||
        (materials>1 && (!slots || !textures)) || (bc3Mask && !states))
        throw std::runtime_error("Invalid material table");
    for (size_t i=0;slots && i<counts.size();++i)
        if (slots[i]>=materials) throw std::runtime_error("Invalid material index");
    const auto& screen = resources.target.footprint.Footprint;
    if (d.width != screen.Width || d.height != screen.Height || d.vertex_count > resources.capacity)
        throw std::runtime_error("Incompatible batch resources");
    // Allocate a distinct upload for each bound SRV, even for equal dimensions.
    // Retain the pool between frames; store indices across vector growth.
    size_t binding[24];
    for (UINT i=0;i<materials;++i) {
        const auto& spec=states ? states[i] : d;
        auto fmt=(bc3Mask & (1u<<i)) ? DXGI_FORMAT_BC3_UNORM : resources.defaultFormat;
#if TA_CHAIN
        // BC1 occupies half a byte per texel. All admitted BC2 shapes
        // are block aligned and use level zero. BC3 is marked separately.
        if (depth && spec.depth_write && spec.mip_count==1 &&
            spec.texture_bytes==spec.texture_width*spec.texture_height && !(bc3Mask & (1u<<i)))
            fmt=DXGI_FORMAT_BC2_UNORM;
#endif
#ifdef TA_CAMERA_BLEND
        if(depth && spec.alpha_ref==256) fmt=DXGI_FORMAT_B8G8R8A8_UNORM;
#endif
        if (!spec.mip_count || spec.mip_count>PGRAPH_PROJECTIVE_MIPS ||
            spec.mip_first>spec.mip_last || spec.mip_last>=spec.mip_count ||
            !spec.texture_width || !spec.texture_height || !(textures ? textures[i] : texture))
            throw std::runtime_error("Invalid material");
        size_t j=0;
#ifdef TA_REUSE_SLOT
        size_t vacant=resources.textures.size();
#endif
        for (;j<resources.textures.size();++j) {
            auto& m=resources.textures[j];
            auto& f=m.footprint.Footprint;
            if (f.Format!=fmt || f.Width!=spec.texture_width || f.Height!=spec.texture_height ||
                m.layouts.size()!=spec.mip_count) continue;
            UINT k=0;
            while (k<i && binding[k]!=j) ++k;
#ifdef TA_REUSE_SLOT
            if(k!=i) continue;
            if(vacant==resources.textures.size()) vacant=j;
            if(m.initialized && m.uploaded.size()==spec.texture_bytes &&
               !memcmp(m.uploaded.data(),textures ? textures[i] : texture,spec.texture_bytes)){
                vacant=j;
                break;
            }
#else
            if (k==i) break;
#endif
        }
#ifdef TA_REUSE_SLOT
        j=vacant;
#endif
        if (j==resources.textures.size())
            resources.textures.emplace_back(ctx,spec.texture_width,spec.texture_height,fmt,
                D3D12_RESOURCE_FLAG_NONE,D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,spec.mip_count);
        auto& m=resources.textures[j];
        UINT64 bytes=0;
        for (UINT level=0;level<spec.mip_count;++level) bytes+=m.strides[level]*m.heights[level];
        if (bytes!=spec.texture_bytes) throw std::runtime_error("Invalid mip span");
        binding[i]=j;
    }
    size_t total = 0;
    for (UINT count : counts) {
        if (!count || count%3) throw std::runtime_error("Incomplete triangle list");
        total += count;
    }
    if (total+tail != d.vertex_count || tail>48 || tail%3 || (tail && depth)) throw std::runtime_error("Invalid batch size");
#ifdef TA_INTEGER_FOG
    if(depth && !d.depth_write && states && slots && textures && !tail && !residentColor &&
       !residentDepth && !getenv("TA_PAIR") && d.width==608 && d.height==464 &&
       (states[slots[0]].alpha_ref==768 || states[slots[0]].alpha_ref==1024)){
        static FogPass fog(ctx);
        LARGE_INTEGER begin,end;
        QueryPerformanceCounter(&begin);
        fog.run(ctx,vertices,counts,slots,materials,states,textures,color,depth);
        QueryPerformanceCounter(&end);
        return 1e6*double(end.QuadPart-begin.QuadPart)/ctx.frequency;
    }
#endif
    check(ctx.allocator->Reset());
    if (!blend && !d.depth_write) throw std::runtime_error("Unsupported opaque depth state");
    auto pso=blend ? (d.depth_write ? ctx.blendWrite.Get() : ctx.blendRead.Get()) : ctx.pipeline.Get();
    if (depth && additive && blend && !d.depth_write) pso=ctx.blendAddRead.Get();
    if (depth && d.depth_func==7 && blend && !d.depth_write)
        pso=additive ? ctx.particleAdd.Get() : ctx.particleAlpha.Get();
    if (!depth) pso=additive ? ctx.screenAdd.Get() : ctx.screenAlpha.Get();
    if(factor>=0) pso=ctx.particleConstant.Get();
    check(ctx.list->Reset(ctx.allocator.Get(),pso));
    if(factor>=0) {
        float a=factor/255.0f;
        const float rgba[]={a,a,a,a};
        ctx.list->OMSetBlendFactor(rgba);
    }
    // D24 occupies the low bits of plane zero. Stencil is disabled and preserved on the CPU.
#ifdef TA_STEADY
    static const bool paired=getenv("TA_PAIR")!=nullptr;
    UINT pitch=depth && !paired ? 2560 : 0;
#else
    std::vector<UINT> z(depth ? d.width*d.height : 0);
    for (size_t i=0; i<z.size(); ++i) z[i] = depth[i] >> 8;
#endif
#ifdef TA_SYNC_CHAINS
    // Share only the synchronous color surface. Surface::initialize
    // proves the full input against completed readback before reuse.
    // D24 is kept within a joined submission only. After a publication
    // always re-import it, even when the guest addresses have not changed.
    if(depth && !residentColor && !residentDepth && pitch==2560 && !tail &&
       !verifyDepth && d.width==608 && d.height==464){
        static Surface sharedColor(ctx,608,464,DXGI_FORMAT_B8G8R8A8_UNORM,
            D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_RENDER_TARGET);
        residentColor=&sharedColor;
    }
#endif
    auto& target = residentColor ? *residentColor : resources.target;
    auto& depthTarget = residentDepth ? *residentDepth : resources.depthTarget;
#ifdef TA_STEADY
    LARGE_INTEGER stageBegin,stageEnd;
    QueryPerformanceCounter(&stageBegin);
#ifdef TA_RELEASE_COST
    ctx.list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2);
#endif
#ifdef TA_ASYNC
    const bool queued=flight.arm && liveEnabled && depth && pitch==2560 &&
        d.height==464 && d.width==608 && d.depth_write && factor<0 && !tail;
#endif
#ifdef TA_TARGET_REGIONS
    bool eligibleRegion=queued;
#ifdef TA_SYNC_REGIONS
    // One scissor covers all materials. Never narrow the independent replay.
    eligibleRegion|=liveEnabled && depth && pitch==2560 && d.width==608 &&
                    d.height==464 && !tail && !verifyDepth;
#endif
    const bool region=eligibleRegion && d.left==32 && d.top==16 && d.right==608 && d.bottom==464;
#ifdef TA_DEPTH_FIRST
    // A completed color snapshot and a distinct, checked guest Z range.
    // Stage Z before the CPU reads the prior color readback. The original
    // graphics list still handles misses and owns the only release signal.
    const bool depthFirst=queued && residentColor && residentDepth &&
        target.published && (!target.partial || region) && !verifyDepth &&
        (counts.size()!=1 || materials!=1);
    if(depthFirst){
        depthTarget.initialize(ctx,depth,pitch,true);
        ctx.dispatchTransfers(pso);
    }
#endif
#ifdef TA_PROVED_CLEAR
    bool clearC=residentColor && pitch==2560 && target.clearVerified(ctx,color,false,region);
    bool clearZ=residentDepth && pitch==2560 && depthTarget.clearVerified(ctx,depth,true,region);
    if(clearC || clearZ){
        static UINT64 count=0, colors=0, depths=0;
        colors+=clearC; depths+=clearZ;
        if(++count%64==0) fprintf(stderr,"[proved-clear] %u %llu %llu\n",liveFlip,colors,depths);
    }
    if(!clearC)
#endif
    target.initialize(ctx,color,pitch,false,region);
#ifdef TA_SYNC_REGIONS
    if(region && !queued){
        static UINT64 groups=0,reuses=0;
        reuses+=target.reused;
        if(++groups%256==0)
            fprintf(stderr,"[sync-region] %u %llu %llu\n",liveFlip,groups,reuses);
    }
#endif
    if(region){
        static unsigned regions=0,hits=0;
        hits+=target.reused;
        if(++regions%1000==0) fprintf(stderr,"[regions] flip=%u groups=%u reused=%u\n",liveFlip,regions,hits);
    }
#else
    target.initialize(ctx,color,pitch);
#endif
#ifdef TA_PROVED_CLEAR
    if(!clearZ)
#endif
#ifdef TA_DEPTH_FIRST
    if(!depthFirst)
#endif
    if(depth) depthTarget.initialize(ctx,depth,pitch,true);
#ifdef TA_EARLY_TARGETS
    // Target copies have no descriptor dependencies. The CPU can prepare
    // textures and geometry while these execute on the same direct queue.
#ifdef TA_TRANSFER_CACHE
    bool splitTargets=queued || packSync;
#ifdef TA_COMPACT_SUBMIT
    // A resident color plane leaves only the depth upload before the
    // material list. For one batch, retain commands on the same list.
    // The same final fence still covers all transitions and readbacks.
    if(queued && residentColor && target.reused && counts.size()==1 && materials==1){
        splitTargets=false;
        ctx.transferSerial=ctx.serial+1;
        static UINT64 combined=0;
        if((++combined%128)==1) fprintf(stderr,"[compact-submit] %u %llu\n",liveFlip,combined);
    }
#endif
#ifdef TA_EE_SUBMIT
    // Record uploads inline for release groups in an effect frame and its
    // successor. The prior frame covers draws before the first effect.
    // Never combine across a fence or change the guest release serial.
    if(depth && !d.depth_write && (d.alpha_ref==768 || d.alpha_ref==1024))
        ctx.lastEffect=liveFlip;
    if(queued && splitTargets && ctx.lastEffect!=UINT_MAX &&
       liveFlip-ctx.lastEffect<=1 && !tail && factor<0 && !verifyDepth){
        splitTargets=false;
        ctx.transferSerial=ctx.serial+1;
        ++ctx.foldedCalls;
    }
#endif
#ifdef TA_SCHEDULE_DEPTH
    // No dynamic blend factor or other graphics state may be lost on reset.
    // A separate list only changes issue time, never retirement policy.
    splitTargets|=depth && pitch==2560 && d.width==608 && d.height==464 &&
                  factor<0 && !tail && !verifyDepth;
#endif
#ifdef TA_SCHEDULE_COST
    ctx.markSerial=ctx.serial+1;
    ctx.splitCost=splitTargets;
    ctx.list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,4);
#endif
#ifdef TA_DEPTH_FIRST
    if(depthFirst){
        static UINT64 starts=0,hits=0;
        hits+=target.reused;
        if(++starts%1024==0) fprintf(stderr,"[depth-first] %u %llu %llu\n",liveFlip,starts,hits);
        splitTargets=false;
    }
#endif
    if(splitTargets) ctx.dispatchTransfers(pso);
#ifdef TA_SCHEDULE_COST
    ctx.list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,5);
#endif
#else
    if(queued) ctx.dispatchTransfers(pso);
#endif
#endif
#else
    target.initialize(ctx, color);
    if (depth) depthTarget.initialize(ctx, z.data());
#endif
    UINT stride=ctx.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=ctx.srv->GetCPUDescriptorHandleForHeapStart();
    for (UINT i=0;i<materials;++i) {
        auto& m=resources.textures[binding[i]];
#ifdef TA_TRANSFER_CACHE
        const BYTE* input=textures ? textures[i] : texture;
        const UINT length=states ? states[i].texture_bytes : d.texture_bytes;
        static UINT64 requests=0,hits=0,requested=0,saved=0;
        requested+=length;
        // Binding above has validated format, extents, mip count and byte span.
        // Only this immutable sampled resource can skip COPY_DEST transitions.
        if(m.initialized && m.uploaded.size()==length && !memcmp(input,m.uploaded.data(),length)){
            ++hits;
            saved+=length;
        }else{
            m.uploaded.assign(input,input+length);
            m.initialize(ctx,m.uploaded.data());
        }
#ifdef THIRDAGE_STANDARD_RENDERER
        if(++requests%4096==0)
            fprintf(stderr,"[texture-cache] requests=%llu hits=%llu bytes=%llu saved=%llu\n",requests,hits,requested,saved);
#else
        if(++requests%4096==0)
            fprintf(stderr,"[transfer-cache] %u %llu %llu %llu %llu\n",liveFlip,requests,hits,requested,saved);
#endif
#else
        m.initialize(ctx,textures ? textures[i] : texture);
#endif
        ctx.device->CreateShaderResourceView(m.image.Get(),nullptr,cpu);
        cpu.ptr+=stride;
    }
#ifdef TA_STEADY
    QueryPerformanceCounter(&stageEnd);
    ctx.stageTicks+=stageEnd.QuadPart-stageBegin.QuadPart;
#endif
#if defined(TA_ASYNC) && !defined(TA_EARLY_TARGETS)
    if(queued) {
#if defined(TA_CAMERA_BLEND) && !defined(TA_SPLIT_UPLOADS)
        // Record copies and draws on the same direct list. The final fence
        // covers both, including all transitions and the two readbacks.
        ctx.transferSerial=ctx.serial+1;
#else
        ctx.dispatchTransfers(pso);
#endif
    }
#endif
    auto rtv = ctx.rtv->GetCPUDescriptorHandleForHeapStart();
    auto dsv = ctx.dsv->GetCPUDescriptorHandleForHeapStart();
    ctx.device->CreateRenderTargetView(target.image.Get(), nullptr, rtv);
    if (depth) ctx.device->CreateDepthStencilView(depthTarget.image.Get(), nullptr, dsv);

    UINT vertexBytes = d.vertex_count * sizeof(*vertices);
    auto& vb = resources.vb;
    void* data;
#ifdef TA_LEAN_DRAWS
    // Only indexed draws fetch from the raw SRV. A mixed group still
    // needs the full ordinary VB with its original offsets.
    bool rawOnly=!verifyDepth && liveEnabled && depth && slots==liveSlots && slots && !tail &&
                 liveStream.draws && liveStream.draws==counts.size();
    if(rawOnly) for(UINT i=0;i<counts.size();++i)
        if(!liveStream.ranges[i].count){rawOnly=false;break;}
    if(!rawOnly)
#endif
    {
        check(vb->Map(0, nullptr, &data));
        memcpy(data, vertices, vertexBytes);
        vb->Unmap(0, nullptr);
    }
    D3D12_VERTEX_BUFFER_VIEW view{vb->GetGPUVirtualAddress(), vertexBytes, sizeof(*vertices)};
    struct {
        float width, height, textureWidth, textureHeight;
        UINT alphaFunc, alphaRef, u, v, linear; float bias; UINT firstMip,lastMip;
    } constants{float(d.width),float(d.height),float(d.texture_width),float(d.texture_height),
                d.alpha_func,d.alpha_ref,d.address_u,d.address_v,d.filter_linear,bias,d.mip_first,d.mip_last};
    D3D12_VIEWPORT viewport{0,0,float(d.width),float(d.height),0,1};
    D3D12_RECT rect{LONG(d.left),LONG(d.top),LONG(d.right),LONG(d.bottom)};
    auto list = ctx.list.Get();
    list->SetGraphicsRootSignature(ctx.root.Get());
    ID3D12DescriptorHeap* heaps[] = {ctx.srv.Get()};
    list->SetDescriptorHeaps(1, heaps);
    list->SetGraphicsRoot32BitConstants(0,12,&constants,0);
    list->SetGraphicsRoot32BitConstant(0,depth ? 0 : 1,12);
    list->SetGraphicsRootDescriptorTable(1,ctx.srv->GetGPUDescriptorHandleForHeapStart());
    list->RSSetViewports(1,&viewport);
#ifdef TA_STAGE_COST
    if(replayStage>=2){rect.right=rect.left+1;rect.bottom=rect.top+1;}
#endif
    list->RSSetScissorRects(1,&rect);
    list->OMSetRenderTargets(1,&rtv,FALSE,depth ? &dsv : nullptr);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->IASetVertexBuffers(0,1,&view);
#ifdef TA_LIVE_VP
#ifdef TA_PACK_FIXED
    PackedRuns runs;
    bool packing=flight.arm || packSync;
#endif
    bool indexed=liveEnabled && depth && slots==liveSlots && liveStream.draws;
    if(indexed){
        check(ctx.raw->Map(0,nullptr,&data));
        memcpy(data,liveStream.data,liveStream.used*16);
        ctx.raw->Unmap(0,nullptr);
        check(ctx.indices->Map(0,nullptr,&data));
#ifdef TA_REUSE_SLOT
        if(!packing)
#endif
        memcpy(data,liveStream.indices,liveStream.indexCount*2);
#ifdef TA_PACK_FIXED
        if(packing) runs.build(UINT(counts.size()),slots,static_cast<uint16_t*>(data));
#endif
        ctx.indices->Unmap(0,nullptr);
        D3D12_INDEX_BUFFER_VIEW ib={ctx.indices->GetGPUVirtualAddress(),liveStream.indexCount*2,DXGI_FORMAT_R16_UINT};
        list->IASetIndexBuffer(&ib);
    }
#endif
#ifdef TA_CHECK_VP
    // One draw at a time. Five clipping planes can produce six triangles.
    static unsigned probes;
    Resource so,read,zero;
    UINT start=0,expected=0,sourceCount=0,slot=0;
    constexpr UINT capacity=16+65536*56;
#endif
    UINT first = 0;
#if defined(TA_SCHEDULE_DEPTH) && !defined(TA_RELEASE_COST) && !defined(TA_COMPACT_TIMING)
    const bool measureDraw=false;
#elif defined(TA_EARLY_TARGETS) && !defined(TA_RELEASE_COST)
    const bool measureDraw=!queued;
#else
    const bool measureDraw=true;
#endif
    if(measureDraw) list->EndQuery(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
#ifdef TA_DRAW_COST
    memset(ctx.tri,0,sizeof(ctx.tri));
    ctx.calls=0; ctx.mat=materials; ctx.groups=UINT(counts.size());
    ctx.shape=d.texture_width*10000+d.texture_height;
    ctx.flags=unsigned(queued)*8+unsigned(depth!=nullptr)*4+unsigned(d.depth_write)*2+unsigned(blend!=0);
#endif
#ifdef TA_LEAN_DRAWS
    ID3D12PipelineState* active=pso;
    static UINT64 rawGroups=0, skippedBytes=0, skippedStates=0;
    if(rawOnly){
        skippedBytes+=vertexBytes;
        if(++rawGroups%2048==0) fprintf(stderr,"[lean] %u %llu %llu %llu\n",liveFlip,rawGroups,skippedBytes,skippedStates);
    }
#endif
    UINT batch=0, previous=UINT_MAX;
    for (size_t run=0;run<counts.size();++run) {
        UINT count=counts[run];
        if (slots) {
            UINT index=slots[batch++];
#if defined(TA_JOIN_MATERIALS) && !defined(TA_LIVE_VP)
            // Adjacent full triangles reference the identical immutable state
            // and texture snapshot. Stay inside this submission and its fence.
            if(depth && states && !tail && !verifyDepth){
                while(run+1<counts.size() && slots[batch]==index){
                    count+=counts[++run];
                    ++batch;
                }
            }
#endif
            if (index!=previous) {
                previous=index;
                if (states) {
                    const auto& spec=states[index];
#ifdef TA_FOREST_EE
                    // Read-only DXT3 groups share uploads and a final fence.
                    // Switch the destination factor in original draw order.
                    if(depth && !d.depth_write && (spec.alpha_ref==768 || spec.alpha_ref==1024)){
                        auto next=spec.alpha_ref==768 ? ctx.blendAddRead.Get() : ctx.blendRead.Get();
                        if(next!=pso) list->SetPipelineState(next);
                        pso=next;
                    }else
#endif
#ifdef TA_CAMERA_Z
                    if(depth && d.depth_write && spec.alpha_ref==512){
                        if(pso!=ctx.cameraDepth.Get())list->SetPipelineState(ctx.cameraDepth.Get());
                        pso=ctx.cameraDepth.Get();
                    }else
#endif
                    if (depth && d.depth_write && blendMask) {
                        auto next=(blendMask & (1u<<index)) ? ctx.blendWrite.Get() : ctx.pipeline.Get();
#ifdef TA_LEAN_DRAWS
                        if (!rawOnly)
#endif
                        if (next!=pso) list->SetPipelineState(next);
                        pso=next;
                    }
#if TA_CHAIN >= 2
                    if (!depth && materials==2)
                        list->SetPipelineState(index ? ctx.screenAlpha.Get() : ctx.screenAdd.Get());
#endif
#ifdef TA_CAMERA_BLEND
#ifdef TA_FOREST_EE
                    constants.alphaRef=(spec.alpha_ref==768 || spec.alpha_ref==1024) ? 0 : spec.alpha_ref;
#else
                    constants.alphaRef=spec.alpha_ref;
#endif
#endif
                    constants.u=spec.address_u;
                    constants.v=spec.address_v;
                    constants.textureWidth=float(spec.texture_width);
                    constants.textureHeight=float(spec.texture_height);
                    constants.linear=spec.filter_linear;
                    constants.bias=biases ? biases[index] : bias;
                    constants.firstMip=spec.mip_first;
                    constants.lastMip=spec.mip_last;
                    list->SetGraphicsRoot32BitConstants(0,12,&constants,0);
                }
                auto gpu=ctx.srv->GetGPUDescriptorHandleForHeapStart();
                gpu.ptr+=stride*index;
                list->SetGraphicsRootDescriptorTable(1,gpu);
            }
        }
#ifdef TA_LIVE_VP
        if(indexed && liveStream.ranges[batch-1].count){
            auto range=liveStream.ranges[batch-1];
#ifdef TA_PACK_FIXED
            if(packing){
                range.count=runs.counts[batch-1];
#ifdef TA_GROUP_RUNS
                range.fixed=runs.route[batch-1];
#endif
                if(!range.count){first+=count;continue;}
            }
#endif
#ifdef TA_DRAW_COST
            ++ctx.calls; ctx.tri[range.fixed]+=range.count/3;
#endif
            if(pso!=ctx.pipeline.Get() && pso!=ctx.blendWrite.Get()) throw std::runtime_error("live VP depth state");
#ifdef TA_LEAN_DRAWS
            bool opaque=pso==ctx.pipeline.Get();
            auto desired=range.fixed==2 ? (opaque?ctx.insideOpaque.Get():ctx.insideBlend.Get()) :
                         range.fixed ? (opaque?ctx.fixedOpaque.Get():ctx.fixedBlend.Get()) :
                                       (opaque?ctx.liveOpaque.Get():ctx.liveBlend.Get());
            if(!rawOnly || desired!=active) list->SetPipelineState(desired);
            else ++skippedStates;
            active=desired;
#else
#ifdef TA_FIXED_GPU
            if(range.fixed==2)
                list->SetPipelineState(pso==ctx.pipeline.Get()?ctx.insideOpaque.Get():ctx.insideBlend.Get());
            else if(range.fixed)
                list->SetPipelineState(pso==ctx.pipeline.Get()?ctx.fixedOpaque.Get():ctx.fixedBlend.Get());
            else
#endif
            list->SetPipelineState(pso==ctx.pipeline.Get()?ctx.liveOpaque.Get():ctx.liveBlend.Get());
#endif
            list->SetGraphicsRootShaderResourceView(2,ctx.raw->GetGPUVirtualAddress()+range.base*16ull);
#ifdef TA_CHECK_VP
            bool probe=!so && probes<96 && range.count<=65536/6 && count>=3;
            if(probe){
                ++probes;
                start=first; expected=count; sourceCount=range.count; slot=batch-1;
                zero=ctx.buffer(16);
                void* ptr;
                check(zero->Map(0,nullptr,&ptr)); memset(ptr,0,16); zero->Unmap(0,nullptr);
                read=ctx.buffer(capacity,true);
                so=ctx.allocate(read->GetDesc(),D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COPY_DEST);
                list->CopyBufferRegion(so.Get(),0,zero.Get(),0,16);
                D3D12_RESOURCE_BARRIER b{};
                b.Transition={so.Get(),0,D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_STREAM_OUT};
                list->ResourceBarrier(1,&b);
                auto addr=so->GetGPUVirtualAddress();
                D3D12_STREAM_OUTPUT_BUFFER_VIEW view={addr+16,capacity-16,addr};
                list->SOSetTargets(0,1,&view);
            }
#endif
#ifdef TA_STAGE_COST
            if(replayStage<3 || (replayStage==3 && range.fixed==2))
#endif
            list->DrawIndexedInstanced(range.count,1,range.first,0,0);
#ifdef TA_CHECK_VP
            if(probe){
                D3D12_STREAM_OUTPUT_BUFFER_VIEW empty{};
                list->SOSetTargets(0,1,&empty);
                D3D12_RESOURCE_BARRIER b{};
                b.Transition={so.Get(),0,D3D12_RESOURCE_STATE_STREAM_OUT,D3D12_RESOURCE_STATE_COPY_SOURCE};
                list->ResourceBarrier(1,&b);
                list->CopyBufferRegion(read.Get(),0,so.Get(),0,capacity);
            }
#endif
#ifdef TA_LEAN_DRAWS
            if(!rawOnly)
#endif
            list->SetPipelineState(pso);
        } else
#endif
#ifdef TA_CAMERA_Z
        if(depth && pso==ctx.cameraDepth.Get()){
            for(UINT i=first;i<first+count;i+=3){
                float tri[3][4];
                for(UINT j=0;j<3;++j) memcpy(tri[j],vertices[i+j].position,16);
                list->SetGraphicsRoot32BitConstants(0,12,tri,16);
                list->DrawInstanced(3,1,i,0);
            }
        }else
#endif
        if (depth) list->DrawInstanced(count, 1, first, 0);
        else for (UINT i=first;i<first+count;i+=3) {
            float tri[3][4];
            for (UINT j=0;j<3;++j) {
                auto& v=vertices[i+j];
                tri[j][0]=v.position[0]; tri[j][1]=v.position[1];
                tri[j][2]=v.uv[0]; tri[j][3]=v.uv[1];
            }
            list->SetGraphicsRoot32BitConstants(0,12,tri,16);
            list->DrawInstanced(3,1,i,0);
        }
#ifdef TA_DRAW_COST
        if(!(indexed && liveStream.ranges[batch-1].count)){
            ctx.calls+=depth ? 1 : count/3;
            ctx.tri[3]+=count/3;
        }
#endif
        first += count;
    }
    if(measureDraw){
        list->EndQuery(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
#ifndef TA_RELEASE_COST
    list->ResolveQueryData(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, ctx.ticks.Get(), 0);
#endif
    }
#if TA_CHAIN >= 2
#ifdef TA_TARGET_REGIONS
    target.clippedRead=depthTarget.clippedRead=region;
#endif
    if (tail) chain_flat(ctx,target,vb.Get(),UINT(total),tail);
    else
#endif
    target.copyOut(ctx);
    const bool readDepth=depth && (TA_CHAIN<3 || d.depth_write || verifyDepth);
    if (readDepth) depthTarget.copyOut(ctx);
    else if (depth) {
        // Surface::initialize expects COPY_SOURCE when a target is recycled.
        depthTarget.transition(ctx,depthTarget.usage,D3D12_RESOURCE_STATE_COPY_SOURCE);
    }
#ifdef TA_ASYNC
#ifdef TA_RELEASE_COST
    list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,3);
    list->ResolveQueryData(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,
#ifdef TA_SCHEDULE_COST
        6,
#else
        4,
#endif
        ctx.ticks.Get(),0);
#endif
    if(queued){
        ctx.submit(true);
        flight.enqueue(ctx,target,depthTarget,color,depth);
        return 0; // GPU timing is unavailable until retirement.
    }
#endif
    ctx.submit();
#ifdef TA_CHECK_VP
    if(so){
        void* ptr;
        check(read->Map(0,nullptr,&ptr));
        UINT emitted=*(UINT*)ptr/56;
        auto p=(const float*)ptr+4;
        unsigned tested=0,rawDiff=0,firstDiff=0,midDiff=0,lastDiff=0,wDiff=0;
        for(UINT k=0;k<emitted && k<65536;k++){
            auto g=p+14*k;
            if(g[12]<1 || g[12]>65536) continue; // clip intersections have no source ID
            UINT id=UINT(g[12])-1,base=liveStream.ranges[slot].base;
            if(base+192+4*id>=liveStream.used) throw std::runtime_error("invalid SO vertex");
            auto a=liveStream.rawPosition[base+id];
            wDiff+=a[3]!=g[13];
            for(int axis=0;axis<2;axis++){
                float x=a[axis],snap=truncf(x*16)/16,inv=1.0f/a[3];
                float mid=(snap*a[3])*inv,last=truncf(mid*16)/16;
                ++tested;
                rawDiff+=x!=g[4+axis]; firstDiff+=snap!=g[6+axis];
                midDiff+=mid!=g[8+axis]; lastDiff+=last!=g[10+axis];
                if((last!=g[10+axis] || k==0) && lastDiff<2 && axis==0)
                    fprintf(stderr,"[snap-point] id=%u cpu=%.9g,%.9g,%.9g,%.9g gpu=%.9g,%.9g,%.9g,%.9g\n",
                        id,x,snap,mid,last,g[4],g[6],g[8],g[10]);
            }
        }
        fprintf(stderr,"[snap] axes=%u raw=%u first=%u mid=%u last=%u w=%u\n",tested,rawDiff,firstDiff,midDiff,lastDiff,wDiff);
        UINT paired=0, shifted=0;
        double peak=0,dx=0;
        UINT worst=0;
        if(emitted==expected && emitted<=65536){
            for(UINT j=0;j<expected;j+=3){
                double delta=0,xy=0;
                for(UINT k=j;k<j+3;k++){
                    auto a=vertices[start+k].position;
                    auto g=p+14*k;
                    double w=g[3];
                    xy=fmax(xy,fmax(fabs((g[0]/w+1)*d.width/2-a[0]),fabs((1-g[1]/w)*d.height/2-a[1])));
                    delta=fmax(delta,fabs(g[2]/w*16777215-a[2]));
                }
                dx=fmax(dx,xy);
                if(xy>0.001){++shifted;continue;}
                ++paired;
                if(delta>peak){peak=delta;worst=j;}
            }
        }
        fprintf(stderr,"[tri-depth] flip=%u slot=%u input=%u cpu=%u gpu=%u paired=%u shifted=%u xy=%g peak=%g tri=%u\n",
            liveFlip,slot,sourceCount,expected,emitted,paired,shifted,dx,peak,worst/3);
        if(paired && peak>0) for(UINT k=worst;k<worst+3;k++){
            auto a=vertices[start+k].position;
            auto g=p+14*k;
            fprintf(stderr,"[tri-z] xy=%g,%g cpu=%.9g gpu=%.9g inv=%.9g/%.9g\n",a[0],a[1],a[2],double(g[2])/g[3]*16777215,a[3],1.0/g[3]);
        }
        read->Unmap(0,nullptr);
    }
#endif
#ifdef TA_STEADY
    QueryPerformanceCounter(&stageBegin);
#endif
#if TA_CHAIN >= 2
    if (tail) finish_flat(color);
    else
#endif
#ifdef TA_STEADY
    target.unpack(color,pitch);
    if(readDepth) depthTarget.unpack(depth,pitch,true);
#else
    target.unpack(color);
    if (readDepth) depthTarget.unpack(z.data());
    if (readDepth) for (size_t i=0; i<z.size(); ++i) depth[i] = (z[i] << 8) | (depth[i] & 255);
#endif
#ifdef TA_STEADY
    QueryPerformanceCounter(&stageEnd);
    ctx.unpackTicks+=stageEnd.QuadPart-stageBegin.QuadPart;
#endif
    if(!measureDraw) return 0; // No GPU timing sample. Output is already published.
    UINT64* times;
    check(ctx.ticks->Map(0, nullptr, reinterpret_cast<void**>(&times)));
#ifdef TA_DRAW_COST
    ctx.reportGroup(times);
#endif
    UINT64 elapsed = times[1] - times[0];
    ctx.ticks->Unmap(0, nullptr);
    return 1e6 * double(elapsed) / ctx.frequency;
}
