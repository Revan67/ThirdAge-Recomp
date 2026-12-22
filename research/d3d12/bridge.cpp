#include "forest_options.h"
#include "projective.hpp"
#include <memory>
#include "screen_reduce.hpp"

static Context& forest_context() { static Context ctx; return ctx; }
#include "depth_mask.hpp"
#if TA_CHAIN >= 2
// Keep the graphics output on the device. The compute reader uses the
// footprint's padded row width, followed by the immutable flat vertices.
static std::unique_ptr<ScreenReduce<true,true>> chained;
static Resource scratch;
static void prepare_chain(Context& ctx) {
    constexpr UINT bytes=640*464*4;
    if (!chained) {
        chained=std::make_unique<ScreenReduce<true,true>>(ctx);
        auto desc=chained->input->GetDesc();
        desc.Width=bytes+48*sizeof(PgraphProjectiveVertex);
        scratch=ctx.allocate(desc,D3D12_HEAP_TYPE_DEFAULT,D3D12_RESOURCE_STATE_COMMON);
    }
}
void chain_flat(Context& ctx,Surface& target,ID3D12Resource* vb,UINT start,UINT count) {
    constexpr UINT bytes=640*464*4;
    const auto& layout=target.footprint.Footprint;
    if (layout.RowPitch!=2560 || layout.Width!=608 || layout.Height!=464 || !count || count>48)
        throw std::runtime_error("Unexpected flat transition");
    prepare_chain(ctx);
    auto list=ctx.list.Get();
    target.transition(ctx,target.usage,D3D12_RESOURCE_STATE_COPY_SOURCE);
    target.transfer(ctx,scratch.Get(),true);
    list->CopyBufferRegion(scratch.Get(),bytes,vb,start*sizeof(PgraphProjectiveVertex),count*sizeof(PgraphProjectiveVertex));
    D3D12_RESOURCE_BARRIER barrier{};
    barrier.Transition={scratch.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
        D3D12_RESOURCE_STATE_COPY_DEST,D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE};
    list->ResourceBarrier(1,&barrier);
    list->SetPipelineState(chained->pipeline.Get());
    list->SetComputeRootSignature(chained->root.Get());
    list->SetComputeRootShaderResourceView(0,scratch->GetGPUVirtualAddress());
    list->SetComputeRootUnorderedAccessView(1,chained->result->GetGPUVirtualAddress());
    list->SetComputeRoot32BitConstant(2,count,0);
    list->Dispatch(76,58,1);
    barrier.Transition={chained->result.Get(),D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES,
        D3D12_RESOURCE_STATE_UNORDERED_ACCESS,D3D12_RESOURCE_STATE_COPY_SOURCE};
    list->ResourceBarrier(1,&barrier);
    list->CopyResource(chained->readback.Get(),chained->result.Get());
}
void finish_flat(UINT* color) {
    void* data;
    check(chained->readback->Map(0,nullptr,&data));
    memcpy(color,data,608*464*4);
    chained->readback->Unmap(0,nullptr);
}
#endif
#ifdef TA_STEADY
#include "forest_warm.hpp"
#endif
extern "C" double forest_submit(const PgraphProjectiveDraw* state,
        const PgraphProjectiveVertex* vertices, const BYTE* const* textures, UINT* color, UINT* depth,
        UINT materials, const UINT* slots, UINT batches, const UINT* counts, float bias, UINT blend,
        const PgraphProjectiveDraw* states, const float* biases, UINT bc3Mask, UINT blendMask) {
    try {
        auto& context=forest_context();
        if (blend==6) {
#ifdef TA_STEADY
            auto& flat=reduction<true>(context);
#else
            static ScreenReduce<true> flat(context);
#endif
            return flat.run(context,*state,vertices,nullptr,color);
        }
        if (blend==3) {
#ifdef TA_STEADY
            auto& reduce=reduction<false>(context);
#else
            static ScreenReduce<> reduce(context);
#endif
            return reduce.run(context,*state,vertices,textures[0],color);
        }
#if TA_CHAIN >= 2
        if (blend==7) {
#ifdef TA_STEADY
            auto& screen=screen_pool(context);
#else
            static BatchResources screen(context,[](PgraphProjectiveDraw d) {
                d.vertex_count=60; return d;
            }(*state),DXGI_FORMAT_B8G8R8X8_UNORM);
#endif
            if (batches<2 || materials!=2 || state->vertex_count<counts[0]+counts[1])
                throw std::runtime_error("Incomplete screen chain");
            return draw(context,screen,*state,vertices,textures[0],color,nullptr,
                {counts[0],counts[1]},textures,2,slots,0,true,true,states,nullptr,0,0,
                state->vertex_count-counts[0]-counts[1]);
        }
#endif
#ifndef TA_STEADY
        static std::unique_ptr<BatchResources> pool[9];
#endif
        // Particle profiles 9/10 use BC1. Profile 10 carries the captured
        // constant alpha in the upper byte, uniform across this group.
        const int factor=(blend&255)==10 ? int(blend>>8) : -1;
        const bool additiveDepth=blend==8 || blend==9 || factor>=0;
        if (additiveDepth) blend=blend==8 ? 2 : 1;
        auto& resources=pool[blend>=3 ? 6+blend-3 : blend==2 ? 4 : state->mip_count==4 ? (state->texture_width==256 ? 5 : 3) : state->texture_width==128 ? 0 : state->texture_width==256 ? 1 : 2];
        if (!resources) {
            auto capacity = *state;
            capacity.vertex_count = 60000;
            resources = std::make_unique<BatchResources>(context, capacity,
                blend>=3 ? DXGI_FORMAT_B8G8R8X8_UNORM : blend==2 ? DXGI_FORMAT_BC2_UNORM : DXGI_FORMAT_BC1_UNORM);
        }
#if TA_CHAIN >= 3
        static const bool verify=getenv("TA_PAIR")!=nullptr;
        if (verify && depth && !state->depth_write) {
            size_t n=size_t(state->width)*state->height;
            std::vector<UINT> c(color,color+n), z(depth,depth+n);
            draw(context,*resources,*state,vertices,textures[0],c.data(),z.data(),
                 std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,true,false,
                 states,biases,bc3Mask,blendMask,0,true);
            auto elapsed=draw(context,*resources,*state,vertices,textures[0],color,depth,
                 std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,true,false,
                 states,biases,bc3Mask,blendMask);
            if (memcmp(z.data(),depth,n*4) || memcmp(c.data(),color,n*4))
                throw std::runtime_error("Omitted readback changed color or depth");
            return elapsed;
        }
#endif
        return draw(context,*resources,*state,vertices,textures[0],color,depth,
                    std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                    states,biases,bc3Mask,blendMask,0,false,factor);
    } catch (HRESULT hr) {
        fprintf(stderr,"[forest] HRESULT %08lX\n",hr);
    } catch (const std::exception& e) {
        fprintf(stderr,"[forest] %s\n",e.what());
    }
    return -1;
}
#ifdef TA_STEADY
extern "C" void forest_metrics(UINT64* row) {
    auto& ctx=forest_context();
    row[0]=ctx.serial; row[1]=ctx.stageTicks; row[2]=ctx.fenceTicks; row[3]=ctx.unpackTicks; row[4]=outside;
}
#endif
