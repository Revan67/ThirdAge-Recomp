#include "depth_diff.hpp"
#include "forest_options.h"
#include "projective.hpp"
#include <memory>
#ifdef TA_ADDRESS_TARGETS
#include "address_targets.hpp"
#endif
#include "screen_reduce.hpp"

static Context& forest_context() { static Context ctx; return ctx; }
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
#ifdef TA_AY8
extern "C" int forest_ay8(const BYTE *params,const BYTE *u,const BYTE *v,const BYTE *y,UINT *dest) {
    try {
        auto& ctx=forest_context();
        static ScreenReduce<false,false,true> pass(ctx);
        static BYTE input[493056];
        memcpy(input,params,512);
        memcpy(input+512,u,81920);
        memcpy(input+82432,v,81920);
        memcpy(input+164352,y,327680);
        for(UINT i=0;i<256;++i){
            float f=i/255.0f;
            memcpy(input+492032+i*4,&f,4);
        }
        PgraphProjectiveDraw d{};
        pass.run(ctx,d,nullptr,input,dest);
        return 1;
    } catch(...) { return 0; }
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
#ifdef TA_LIVE_VP
        liveEnabled=false;
        if(depth && slots==liveSlots && liveStream.draws){
            static unsigned total, groups;
            total+=liveStream.draws;
            if(++groups==1 || groups%1000==0)
                fprintf(stderr,"[live-vp] flip=%u groups=%u draws=%u\n",liveFlip,groups,total);
#if defined(TA_CHECK_VP) || defined(TA_COMPARE_FIXED_GPU)
            static UINT compare[3][640*464];
            bool sample=groups<=8 || groups%127==0;
#ifdef TA_COMPARE_FIXED_GPU
            unsigned nf=0;
            for(UINT j=0;j<batches;j++) if(liveStream.ranges[j].count && liveStream.ranges[j].fixed) ++nf;
            static unsigned eligible;
            sample=nf && (++eligible<=8 || eligible%71==0);
            if(sample) fprintf(stderr,"[fixed-gpu] flip=%u groups=%u fixed=%u\n",liveFlip,eligible,nf);
#endif
            if(sample){
                memcpy(compare[0],color,sizeof(compare[0]));
                memcpy(compare[1],depth,sizeof(compare[1]));
                memcpy(compare[2],depth,sizeof(compare[2]));
                draw(context,*resources,*state,vertices,textures[0],compare[0],compare[1],
                     std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth,
                     states,biases,bc3Mask,blendMask,0,false,factor);
            }
#endif
            liveEnabled=true;
#ifdef TA_STAGE_COST
            // Differential GPU timestamp measurements, never guest output.
            if(groups%13==1 && state->height==464 && state->width==608 && !verify){
                static UINT c[640*464],z[640*464];
                double us[4];
                unsigned tris[3]={};
                for(UINT j=0;j<batches;j++){
                    const auto &r=liveStream.ranges[j];
                    if(r.count) tris[r.fixed]+=r.count/3;
                }
                bool armed=flight.arm;
                flight.arm=false;
                for(unsigned i=0;i<4;i++){
                    unsigned k=(groups/13)%2?3-i:i;
                    replayStage=k+1;
                    for(unsigned y=0;y<464;y++){
                        memcpy(c+640*y,color+640*y,2432);
                        memcpy(z+640*y,depth+640*y,2432);
                    }
                    us[k]=draw(context,*resources,*state,vertices,textures[0],c,z,
                        std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                        states,biases,bc3Mask,blendMask,0,false,factor);
                }
                replayStage=0;
                flight.arm=armed;
                fprintf(stderr,"[stage] %u %u %u %u %u %.3f %.3f %.3f %.3f\n",liveFlip,batches,tris[0],tris[1],tris[2],us[0],us[1],us[2],us[3]);
            }
#endif
#ifdef TA_PROFILE_RCP
            // Four independent draws with identical guest inputs and starting planes.
            // Keep the production draw last and publish only that result.
            if(groups%17==1){
                static UINT c[640*480],z[640*480];
                if(state->height>480) throw std::runtime_error("profile dimensions");
                double us[4];
                bool reverse=(groups/17)%2;
                LARGE_INTEGER stamp;
                QueryPerformanceCounter(&stamp);
                for(int i=0;i<4;i++){
                    bool prior=((i==1 || i==2)!=reverse);
                    memcpy(c,color,2560*state->height);
                    memcpy(z,depth,2560*state->height);
                    auto swap=[&]{
                        context.liveOpaque.Swap(context.priorOpaque);
                        context.liveBlend.Swap(context.priorBlend);
                    };
                    if(prior) swap();
                    us[i]=draw(context,*resources,*state,vertices,textures[0],c,z,
                        std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                        states,biases,bc3Mask,blendMask,0,false,factor);
                    if(prior) swap();
                }
                fprintf(stderr,"[rcp] %lld %u %u %u %d %.4f %.4f %.4f %.4f\n",stamp.QuadPart,
                    liveFlip,liveStream.draws,liveStream.indexCount,int(reverse),us[0],us[1],us[2],us[3]);
            }
#endif
            Surface *residentColor=nullptr,*residentDepth=nullptr;
#ifdef TA_ADDRESS_TARGETS
            static AddressTargets cache;
            AddressTargets::Pair pair;
            if(!verify && state->width==608 && state->height==464){
                pair=cache.acquire(context,color,depth);
                residentColor=pair.color;
                residentDepth=pair.depth;
            }
#endif
            bool packSync=false;
#ifdef TA_SYNC_RUNS
            packSync=!flight.arm && batches>=256 && batches<=2048 && state->height==464 &&
                     state->width==608 && state->depth_write && factor<0 && !verify;
#endif
#ifdef TA_RESIDENT_CHECK
#ifdef TA_VERIFY_ASYNC
            flight.compare=flight.arm && groups%83==0 && state->height==464 && state->width==608 && state->depth_write && factor<0 && !verify;
            bool replaySync=packSync;
#if defined(TA_SCHEDULE_DEPTH) || defined(TA_SYNC_REGIONS) || defined(TA_ADDRESS_TARGETS)
            replaySync|=!flight.arm && groups%11==0 && state->height==464 &&
                        state->width==608 && factor<0 && !verify;
#endif
#ifdef TA_ADDRESS_TARGETS
            if(pair.prior[0] || pair.prior[1]){
                if(flight.arm) flight.compare=true;
                else replaySync=true;
            }
#endif
            if(flight.compare || replaySync){
                for(unsigned y=0;y<464;y++){
                    memcpy(flight.reference[0]+640*y,color+640*y,2432);
                    memcpy(flight.reference[1]+640*y,depth+640*y,2432);
                }
                flight.arm=false;
#ifdef TA_FAST_CLIP
                context.swapClip();
#endif
#ifdef TA_TARGET_REGIONS
                // Independent forced upload, leaving the candidate cache intact.
                auto shape=*state;
                shape.vertex_count=resources->capacity;
                BatchResources baseline(context,shape,resources->defaultFormat);
#else
                resources->target.published=false;
                auto& baseline=*resources;
#endif
                draw(context,baseline,*state,vertices,textures[0],flight.reference[0],flight.reference[1],
                    std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                    states,biases,bc3Mask,blendMask,0,
#if defined(TA_SCHEDULE_DEPTH) || defined(TA_SYNC_REGIONS) || defined(TA_ADDRESS_TARGETS)
                    true, // Keep the reference on one list and read both planes.
#else
                    false,
#endif
                    factor);
#ifdef TA_FAST_CLIP
                context.swapClip();
#endif
                flight.arm=flight.compare;
            }
#endif
            auto &rt=residentColor ? *residentColor : resources->target;
            auto &zt=residentDepth ? *residentDepth : resources->depthTarget;
            unsigned oldC=rt.hits,oldZ=zt.hits;
#ifdef TA_VERIFY_RESIDENT
            static UINT original[2][640*464];
            bool replay=(groups%89==0 && state->height==464 && !verify);
            if(replay) for(unsigned y=0;y<464;y++){
                memcpy(original[0]+640*y,color+640*y,2432);
                memcpy(original[1]+640*y,depth+640*y,2432);
            }
#endif
#endif
            double elapsed=draw(context,*resources,*state,vertices,textures[0],color,depth,
                    std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                    states,biases,bc3Mask,blendMask,0,false,factor,packSync,residentColor,residentDepth);
#ifdef TA_ADDRESS_TARGETS
            cache.record(pair);
#endif
#if defined(TA_VERIFY_ASYNC) && defined(TA_SYNC_RUNS)
            if(replaySync){
                for(unsigned y=0;y<464;y++)
                    if(memcmp(color+640*y,flight.reference[0]+640*y,2432) ||
                       memcmp(depth+640*y,flight.reference[1]+640*y,2432))
                        throw std::runtime_error("synchronous packing mismatch");
                fprintf(stderr,"[sync-match] flip=%u batches=%u\n",liveFlip,batches);
            }
#endif
#ifdef TA_RESIDENT_CHECK
            static unsigned keptC,keptZ;
            bool kept=rt.hits!=oldC || zt.hits!=oldZ;
            keptC+=rt.hits-oldC; keptZ+=zt.hits-oldZ;
            if(groups%1000==0) fprintf(stderr,"[resident] flip=%u groups=%u color=%u depth=%u\n",liveFlip,groups,keptC,keptZ);
#ifdef TA_VERIFY_RESIDENT
            if(replay && kept){
                rt.published=zt.published=false;
                draw(context,*resources,*state,vertices,textures[0],original[0],original[1],
                    std::vector<UINT>(counts,counts+batches),textures,materials,slots,bias,blend!=0,additiveDepth || blend==3 || blend==4,
                    states,biases,bc3Mask,blendMask,0,false,factor);
                for(unsigned y=0;y<464;y++)
                    if(memcmp(original[0]+640*y,color+640*y,2432) || memcmp(original[1]+640*y,depth+640*y,2432))
                    {
                        for(unsigned x=0;x<608;x++){
                            unsigned i=640*y+x;
                            if(original[0][i]!=color[i] || original[1][i]!=depth[i]){
                                fprintf(stderr,"[resident-fault] flip=%u xy=%u,%u color=%08x/%08x depth=%08x/%08x\n",liveFlip,x,y,original[0][i],color[i],original[1][i],depth[i]);
                                break;
                            }
                        }
                        throw std::runtime_error("resident replay mismatch");
                    }
                fprintf(stderr,"[resident-match] flip=%u\n",liveFlip);
            }
#endif
#endif
            liveEnabled=false;
#ifdef TA_COMPACT_TIMING
            static FILE* timing;
            if(!timing){
                std::string path=std::string(getenv("TA_FOREST_DIR"))+"/indexed.csv";
                timing=fopen(path.c_str(),"wb");
                if(!timing) throw std::runtime_error("indexed profile open");
                fprintf(timing,"flip,direct,crossing,program,batches,gpu_us\n");
            }
            unsigned indices[3]={};
            for(UINT j=0;j<batches;j++){
                const auto& range=liveStream.ranges[j];
                if(range.count) indices[range.fixed]+=range.count;
            }
            fprintf(timing,"%u,%u,%u,%u,%u,%.3f\n",liveFlip+1,indices[2],indices[1],indices[0],batches,elapsed);
#endif
#if defined(TA_CHECK_VP) || defined(TA_COMPARE_FIXED_GPU)
            if(sample){
                DepthDiff diff;
                unsigned changed=0, beyond=0, peak=0, zd=0, zp=0,st=0;
                for(unsigned y=16;y<464;y++) for(unsigned i=y*640+32;i<y*640+608;i++){
                    changed+=compare[0][i]!=color[i];
                    unsigned worst=0;
                    for(unsigned shift=0;shift<32;shift+=8){
                        unsigned e=abs(int((compare[0][i]>>shift)&255)-int((color[i]>>shift)&255));
                        if(e>worst)worst=e;
                    }
                    beyond+=worst>2;if(worst>peak)peak=worst;
                    unsigned z=abs(int(compare[1][i]>>8)-int(depth[i]>>8));
                    zd+=z!=0;if(z>zp)zp=z;
                    diff.add(i,compare[2][i],compare[1][i],depth[i]);
                    st+=((compare[1][i]^depth[i])&255)!=0;
                }
                fprintf(stderr,"[vp-diff] flip=%u draws=%u changed=%u beyond=%u peak=%u depth=%u zpeak=%u stencil=%u\n",
                    liveFlip,liveStream.draws,changed,beyond,peak,zd,zp,st);
                if(diff.peak){
                    unsigned i=diff.index;
                    fprintf(stderr,"[vp-depth] group=%u flip=%u refOnly=%u liveOnly=%u both=%u sharedPeak=%u peakXY=%u,%u initial=%u ref=%u live=%u\n",
                        groups,liveFlip,diff.referenceOnly,diff.translatedOnly,diff.both,diff.sharedPeak,
                        i%640,i/640,compare[2][i]>>8,compare[1][i]>>8,depth[i]>>8);
                }
            }
#endif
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
#ifdef TA_EE_SUBMIT
    if(((measuredFlip+1)&7)==0 && ctx.foldedCalls)
        fprintf(stderr,"[ee-submit] %u %llu %llu %llu\n",measuredFlip+1,ctx.serial,ctx.copyCalls,ctx.foldedCalls);
#endif
    if((++measuredFlip & 7)==0 && flight.queued)
        fprintf(stderr,"[queue-count] %u %llu %u\n",measuredFlip,ctx.serial,flight.queued);
#endif
#ifdef TA_DRAW_COST
    ++ctx.measured; ctx.ordinal=0;
#endif
#ifdef TA_SCHEDULE_COST
    ctx.clockFrame();
#endif
    row[0]=ctx.serial; row[1]=ctx.stageTicks; row[2]=ctx.fenceTicks; row[3]=ctx.unpackTicks; row[4]=outside;
}
#endif
