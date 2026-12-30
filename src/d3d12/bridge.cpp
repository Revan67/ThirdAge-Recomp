#include "depth_diff.hpp"
#include "forest_options.h"
#include "projective.hpp"
#include <memory>
#include "screen_reduce.hpp"

static Context& forest_context() { static Context ctx; return ctx; }

#ifdef THIRDAGE_STANDARD_RENDERER
#include "menu_pass.h"

extern "C" int forest_menu(MenuMode mode, const PgraphProjectiveVertex* v, unsigned count,
                           const BYTE* texture, unsigned width, unsigned height,
                           UINT* color, const UINT* depth) {
    try {
        auto& ctx=forest_context();
        PgraphProjectiveDraw m{};
        m.texture_width=width;
        m.texture_height=height;
        if(mode==MENU_REDUCE) {
            static ScreenReduce<> reduce(ctx);
            m.width=m.height=m.right=m.bottom=256;
            m.texture_bytes=width*height*4;
            m.vertex_count=count;
            reduce.run(ctx,m,v,texture,color);
            return 1;
        }
        // Only material slot zero is used. An image upload replaces that
        // slot in full, and its byte length differs from all BC textures.
        static FogPass pass(ctx);
        if(mode==MENU_ADD || mode==MENU_GLOW || mode==MENU_DIFFUSE) {
            pass.run(ctx,v,{count},nullptr,0,nullptr,nullptr,color,nullptr,
                     mode==MENU_DIFFUSE?6:9,mode==MENU_GLOW?FogPass::menuGlow:0,
                     nullptr,nullptr,texture);
        } else {
            const bool particles=mode==MENU_PARTICLES;
            const UINT slot=0;
            m.texture_bytes=width*height;
            m.mip_count=1;
            m.address_u=m.address_v=particles?1:3;
            m.depth_func=particles?6:7;
            m.alpha_func=particles?7:6;
            m.alpha_ref=particles?1024:2;
            pass.run(ctx,v,{count},&slot,1,&m,&texture,color,depth,0,
                     particles?0:mode==MENU_BC3?FogPass::menuBC3:FogPass::menuBC2);
        }
        return 1;
    } catch(HRESULT hr) {
        fprintf(stderr,"[menu] D3D12 error %08lx\n",(unsigned long)hr);
    } catch(const std::exception& e) {
        fprintf(stderr,"[menu] %s\n",e.what());
    }
    return 0;
}

extern "C" int forest_depth_only(const PgraphProjectiveVertex* v, unsigned count,
                                 UINT* depth, unsigned func, unsigned clampZ) {
    try {
        auto& ctx=forest_context();
        static FogPass pass(ctx);
        pass.runDepth(ctx,v,count,depth,func,clampZ!=0);
        return 1;
    } catch(HRESULT hr) {
        fprintf(stderr,"[depth-only] D3D12 error %08lx\n",(unsigned long)hr);
    } catch(const std::exception& e) {
        fprintf(stderr,"[depth-only] %s\n",e.what());
    }
    return 0;
}
#endif
#ifdef TA_COMBAT_EFFECTS
using CombatScale = ScreenReduce<false,false,false,false,false,true>;
using CombatPing = ScreenReduce<false,false,false,false,true>;
using CombatFeedback = ScreenReduce<false,false,false,true>;
// The bridge has one forest_context. Warm and draw must use the same instances.
template<class Pass> static Pass& combat_reduction(Context& ctx) {
    static Pass instance(ctx);
    return instance;
}
static ReductionSource& reduction_source(){
    static ReductionSource previous;
    return previous;
}
extern "C" int forest_scale_alpha(const PgraphProjectiveVertex* v,unsigned n,UINT* dst,const BYTE* src){
    try{
        auto& ctx=forest_context();
        auto& pass=combat_reduction<CombatScale>(ctx);
        PgraphProjectiveDraw d{};
        d.width=d.height=d.right=d.bottom=256;
        d.texture_width=640; d.texture_height=480; d.texture_bytes=640*480*4;
        d.vertex_count=n;
        pass.run(ctx,d,v,src,dst,&reduction_source());
        return 1;
    }catch(...){return 0;}
}
extern "C" int forest_diffuse_depth(const PgraphProjectiveVertex* v,unsigned n,UINT* dst,UINT* depth){
    try{
        auto& ctx=forest_context();
        static FogPass pass(ctx);
        pass.run(ctx,v,{n},nullptr,0,nullptr,nullptr,dst,depth,16,0,nullptr,depth);
        return 1;
    }catch(...){return 0;}
}
extern "C" int forest_ping(const PgraphProjectiveVertex* v,unsigned n,UINT* dst,const BYTE* src){
    try{
        auto& ctx=forest_context();
        auto& pass=combat_reduction<CombatPing>(ctx);
        PgraphProjectiveDraw d{};
        d.width=d.height=d.right=d.bottom=d.texture_width=d.texture_height=256;
        d.texture_bytes=256*256*4;
        d.vertex_count=n;
        pass.run(ctx,d,v,src,dst,&reduction_source());
        return 1;
    }catch(...){return 0;}
}
extern "C" int forest_feedback(const PgraphProjectiveVertex* v,UINT n,UINT* dst){
    try{
        auto& ctx=forest_context();
        auto& pass=combat_reduction<CombatFeedback>(ctx);
        PgraphProjectiveDraw d{};
        d.width=d.height=d.right=d.bottom=256;d.vertex_count=n;
        pass.run(ctx,d,v,nullptr,dst);
        return 1;
    }catch(...){return 0;}
}
extern "C" int forest_color_only(const PgraphProjectiveVertex *v,unsigned count,unsigned mode,UINT *dst,const BYTE* image){
    try {
        auto& ctx=forest_context();
        static FogPass pass(ctx);
        pass.run(ctx,v,{count},nullptr,0,nullptr,nullptr,dst,nullptr,mode,0,nullptr,nullptr,image);
        return 1;
    } catch (...) {return 0;}
}
#endif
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
#ifdef TA_COMBAT_EFFECTS
        if(blend==111 || blend==118){
            static FogPass camera(context);
            camera.run(context,vertices,std::vector<UINT>(counts,counts+batches),
                       slots,materials,states,textures,color,depth,0,blend-100,biases,depth);
            return 0;
        }
        if(blend==116 || blend==117 || blend==103 || blend==108 || blend==113 || blend==114 || blend==115){
            static FogPass ordered(context);
            ordered.run(context,vertices,std::vector<UINT>(counts,counts+batches),
                        slots,materials,states,textures,color,depth,0,blend-100);
            return 0;
        }
#endif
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
#if defined(TA_CAMERA_BLEND) && defined(TA_ASYNC)
    // One final submission per serial. Split and early-target modes
    // issue an additional copy-only call per queued release.
    static unsigned measuredFlip;
    if((++measuredFlip & 7)==0 && flight.queued)
        fprintf(stderr,"[queue-count] %u %llu %u\n",measuredFlip,ctx.serial,flight.queued);
#endif
    row[0]=ctx.serial; row[1]=ctx.stageTicks; row[2]=ctx.fenceTicks; row[3]=ctx.unpackTicks; row[4]=outside;
}
#endif
