#ifndef TA_CHAIN
#define TA_CHAIN 0
#endif
// Offscreen, single-sample NV2A projective triangle replay.
#include <windows.h>
#include <emmintrin.h>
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

struct Context {
    ComPtr<ID3D12Device> device;
    ComPtr<ID3D12CommandQueue> queue;
    ComPtr<ID3D12CommandAllocator> allocator;
    ComPtr<ID3D12GraphicsCommandList> list;
    ComPtr<ID3D12Fence> fence;
    ComPtr<ID3D12RootSignature> root;
    ComPtr<ID3D12PipelineState> pipeline, blendWrite, blendRead, blendAddRead, particleAdd, particleAlpha, particleConstant, screenAlpha, screenAdd;
    ComPtr<ID3D12DescriptorHeap> srv, rtv, dsv;
    UINT64 serial = 0, stageTicks=0, unpackTicks=0;
    UINT64 frequency = 0;
    ComPtr<ID3D12QueryHeap> timestamps;
    Resource ticks;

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
        D3D12_QUERY_HEAP_DESC queries{D3D12_QUERY_HEAP_TYPE_TIMESTAMP, 2};
        check(device->CreateQueryHeap(&queries, IID_PPV_ARGS(&timestamps)));
        ticks = buffer(2*sizeof(UINT64), true);
    }

    void makePipeline() {
        D3D12_DESCRIPTOR_RANGE range{D3D12_DESCRIPTOR_RANGE_TYPE_SRV, 1};
        D3D12_ROOT_PARAMETER args[2]{};
        args[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
        args[0].Constants = {0, 0, 28};
        args[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        args[1].DescriptorTable = {1, &range};
        args[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;
        D3D12_STATIC_SAMPLER_DESC sampler{};
        sampler.AddressU = sampler.AddressV = sampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
        // Point mode uses Texture2D.Load. Sample is the filtered BC1 path.
        sampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
        sampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
        sampler.MaxAnisotropy = 1;
        sampler.MaxLOD = 15;
        D3D12_ROOT_SIGNATURE_DESC desc{2, args, 1, &sampler,
            D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT};
        ComPtr<ID3DBlob> signature, vs, ps;
        check(D3D12SerializeRootSignature(&desc, D3D_ROOT_SIGNATURE_VERSION_1, &signature, nullptr));
        check(device->CreateRootSignature(0, signature->GetBufferPointer(), signature->GetBufferSize(),
                                          IID_PPV_ARGS(&root)));
        std::string shader(projective_shader);
        auto patch=[&](const std::string& key,const char* value) {
            shader.replace(shader.find(key),key.size(),value);
        };
        patch("uint linearFilter;", "uint linearFilter; float bias; uint firstMip; uint lastMip; uint flatPass; float3 pad; float4 v0; float4 v1; float4 v2;");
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
    ~Context() { if(completion) CloseHandle(completion); }
#endif
    void submit() {
        check(list->Close());
        ID3D12CommandList* commands[] = {list.Get()};
        queue->ExecuteCommandLists(1, commands);
        check(queue->Signal(fence.Get(), ++serial));
#ifdef TA_STEADY
        // The next CPU read depends on this signal. Do not spin on the queue.
        LARGE_INTEGER begin,end;
        QueryPerformanceCounter(&begin);
        UINT64 done=fence->GetCompletedValue();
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
        QueryPerformanceCounter(&end);
        fenceTicks+=end.QuadPart-begin.QuadPart;
        if(done==UINT64_MAX || done<serial) {
            check(device->GetDeviceRemovedReason());
            throw std::runtime_error("Invalid fence completion");
        }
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

    bool initialized = false;
    void initialize(Context& ctx, const void* input, UINT pitch=0, bool z24=false) {
        if (initialized)
            transition(ctx, readback ? D3D12_RESOURCE_STATE_COPY_SOURCE : usage,
                       D3D12_RESOURCE_STATE_COPY_DEST);
        BYTE* data;
        check(upload->Map(0, nullptr, reinterpret_cast<void**>(&data)));
        auto src=static_cast<const BYTE*>(input);
        for (UINT i=0;i<layouts.size();++i) {
            auto dst=data+layouts[i].Offset;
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
                } else memcpy(dst,src,strides[i]);
                src+=pitch ? pitch : strides[i];
                dst+=layouts[i].Footprint.RowPitch;
            }
        }
        upload->Unmap(0, nullptr);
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

    void copyOut(Context& ctx) {
        transition(ctx, usage, D3D12_RESOURCE_STATE_COPY_SOURCE);
        transfer(ctx, readback.Get(), true);
    }

    void unpack(UINT* output, UINT pitch=0, bool z24=false) {
        BYTE* data;
        check(readback->Map(0, nullptr, reinterpret_cast<void**>(&data)));
        for (UINT y=0; y<rows; ++y) {
            auto dst=output+y*(pitch ? pitch : rowBytes)/4;
            auto src=reinterpret_cast<UINT*>(data+y*footprint.Footprint.RowPitch);
            if(z24) {
                UINT x=0;
                const auto stencil=_mm_set1_epi32(255);
                for(;x+4<=rowBytes/4;x+=4) {
                    auto z=_mm_loadu_si128((const __m128i*)(src+x));
                    auto s=_mm_loadu_si128((const __m128i*)(dst+x));
                    _mm_storeu_si128((__m128i*)(dst+x),_mm_or_si128(
                        _mm_slli_epi32(z,8),_mm_and_si128(s,stencil)));
                }
                for(;x<rowBytes/4;x++) dst[x]=(src[x]<<8)|(dst[x]&255);
            } else memcpy(dst,src,rowBytes);
        }
        readback->Unmap(0, nullptr);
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
double draw(Context& ctx, BatchResources& resources, const PgraphProjectiveDraw& d, const PgraphProjectiveVertex* vertices,
          const BYTE* texture, UINT* color, UINT* depth,
          const std::vector<UINT>& counts, const BYTE* const* textures=nullptr,
          UINT materials=1, const UINT* slots=nullptr, float bias=0, bool blend=false, bool additive=false,
          const PgraphProjectiveDraw* states=nullptr, const float* biases=nullptr, UINT bc3Mask=0, UINT blendMask=0, UINT tail=0, bool verifyDepth=false, int factor=-1) {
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
        if (!spec.mip_count || spec.mip_count>PGRAPH_PROJECTIVE_MIPS ||
            spec.mip_first>spec.mip_last || spec.mip_last>=spec.mip_count ||
            !spec.texture_width || !spec.texture_height || !(textures ? textures[i] : texture))
            throw std::runtime_error("Invalid material");
        size_t j=0;
        for (;j<resources.textures.size();++j) {
            auto& m=resources.textures[j];
            auto& f=m.footprint.Footprint;
            if (f.Format!=fmt || f.Width!=spec.texture_width || f.Height!=spec.texture_height ||
                m.layouts.size()!=spec.mip_count) continue;
            UINT k=0;
            while (k<i && binding[k]!=j) ++k;
            if (k==i) break;
        }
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
    auto& target = resources.target;
    auto& depthTarget = resources.depthTarget;
#ifdef TA_STEADY
    LARGE_INTEGER stageBegin,stageEnd;
    QueryPerformanceCounter(&stageBegin);
    target.initialize(ctx,color,pitch);
    if(depth) depthTarget.initialize(ctx,depth,pitch,true);
#else
    target.initialize(ctx, color);
    if (depth) depthTarget.initialize(ctx, z.data());
#endif
    UINT stride=ctx.device->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);
    auto cpu=ctx.srv->GetCPUDescriptorHandleForHeapStart();
    for (UINT i=0;i<materials;++i) {
        auto& m=resources.textures[binding[i]];
        m.initialize(ctx,textures ? textures[i] : texture);
        ctx.device->CreateShaderResourceView(m.image.Get(),nullptr,cpu);
        cpu.ptr+=stride;
    }
#ifdef TA_STEADY
    QueryPerformanceCounter(&stageEnd);
    ctx.stageTicks+=stageEnd.QuadPart-stageBegin.QuadPart;
#endif
    auto rtv = ctx.rtv->GetCPUDescriptorHandleForHeapStart();
    auto dsv = ctx.dsv->GetCPUDescriptorHandleForHeapStart();
    ctx.device->CreateRenderTargetView(target.image.Get(), nullptr, rtv);
    if (depth) ctx.device->CreateDepthStencilView(depthTarget.image.Get(), nullptr, dsv);

    UINT vertexBytes = d.vertex_count * sizeof(*vertices);
    auto& vb = resources.vb;
    void* data;
    check(vb->Map(0, nullptr, &data));
    memcpy(data, vertices, vertexBytes);
    vb->Unmap(0, nullptr);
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
    list->RSSetScissorRects(1,&rect);
    list->OMSetRenderTargets(1,&rtv,FALSE,depth ? &dsv : nullptr);
    list->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
    list->IASetVertexBuffers(0,1,&view);
    UINT first = 0;
    list->EndQuery(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0);
    UINT batch=0, previous=UINT_MAX;
    for (UINT count : counts) {
        if (slots) {
            UINT index=slots[batch++];
            if (index!=previous) {
                previous=index;
                if (states) {
                    const auto& spec=states[index];
                    if (depth && d.depth_write && blendMask) {
                        auto next=(blendMask & (1u<<index)) ? ctx.blendWrite.Get() : ctx.pipeline.Get();
                        if (next!=pso) list->SetPipelineState(next);
                        pso=next;
                    }
#if TA_CHAIN >= 2
                    if (!depth && materials==2)
                        list->SetPipelineState(index ? ctx.screenAlpha.Get() : ctx.screenAdd.Get());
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
        first += count;
    }
    list->EndQuery(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 1);
    list->ResolveQueryData(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, ctx.ticks.Get(), 0);
#if TA_CHAIN >= 2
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
    ctx.submit();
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
    UINT64* times;
    check(ctx.ticks->Map(0, nullptr, reinterpret_cast<void**>(&times)));
    UINT64 elapsed = times[1] - times[0];
    ctx.ticks->Unmap(0, nullptr);
    return 1e6 * double(elapsed) / ctx.frequency;
}
