// Forest working set observed in the 180-flip allocation survey.
// Only storage and pipelines are warmed. All bytes still come from live draws.
static std::unique_ptr<BatchResources> pool[9];
static BatchResources& screen_pool(Context& ctx) {
    static BatchResources screen(ctx, [] {
        PgraphProjectiveDraw d{};
        d.width=608; d.height=464; d.vertex_count=60;
        return d;
    }(),DXGI_FORMAT_B8G8R8X8_UNORM);
    return screen;
}
template<bool flat> static ScreenReduce<flat>& reduction(Context& ctx) {
    static ScreenReduce<flat> instance(ctx);
    return instance;
}
extern "C" int forest_warm() {
    try {
        auto& ctx=forest_context();
        reduction<true>(ctx);
        reduction<false>(ctx);
#ifdef TA_COMBAT_EFFECTS
        FogPass::prepare(ctx);
        combat_reduction<CombatScale>(ctx);
        combat_reduction<CombatPing>(ctx);
        combat_reduction<CombatFeedback>(ctx);
#endif
        prepare_chain(ctx);
        static UINT empty[640*464], result[20*464];
        float args[12]={};
        depth_pool(ctx).run(ctx,empty,args,result);
        PgraphProjectiveDraw d{};
        d.width=608; d.height=464; d.vertex_count=60000;
        constexpr auto bc1=DXGI_FORMAT_BC1_UNORM, bc2=DXGI_FORMAT_BC2_UNORM,
                       bc3=DXGI_FORMAT_BC3_UNORM, rgb=DXGI_FORMAT_B8G8R8X8_UNORM;
        for(unsigned i=0;i<6;i++)
            pool[i]=std::make_unique<BatchResources>(ctx,d,i==4?bc2:bc1);
        auto add=[&](unsigned i,UINT w,UINT h,DXGI_FORMAT fmt,UINT levels,int count=1) {
            auto& batch=i==6 ? screen_pool(ctx) : *pool[i];
            while(count-->0)
                batch.textures.emplace_back(ctx,w,h,fmt,D3D12_RESOURCE_FLAG_NONE,
                    D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,levels);
        };
        add(0,128,128,bc1,1);
        add(1,256,256,bc1,1);
        add(2,256,256,bc1,1);
        add(2,512,512,bc1,1,2);
        for(unsigned i:{2u,3u,5u}) {
            add(i,128,128,bc1,4);
            add(i,128,64,bc3,4);
            if(i!=2) {
                add(i,128,128,bc2,1);
                add(i,256,256,bc1,4,i==3?6:3);
            }
        }
        add(4,64,64,bc2,1);
        add(4,128,128,bc2,1);
        add(6,256,256,rgb,1);
        add(6,640,480,rgb,1);
        // Additional simultaneous textures seen in the opening 120 forest flips.
        // Allocate storage only. The first real draw still supplies every texel.
        add(0,128,64,bc1,1,2);
        add(0,256,128,bc1,1,3);
        add(0,256,256,bc1,1);
        add(0,128,128,bc1,1);
        add(1,128,64,bc1,1,2);
        add(1,128,128,bc1,1,2);
        add(1,256,128,bc1,1,5);
        add(2,256,256,bc1,4,3);
        add(3,256,256,bc1,4,2);
        add(3,128,128,bc1,4);
        add(4,128,64,bc2,1);
        add(5,128,128,bc1,4);
        // Commit upload pages now. No synthetic material is submitted.
        auto touch=[](Resource& buf) {
            void* mapped;
            D3D12_RANGE read={0,0};
            check(buf->Map(0,&read,&mapped));
            memset(mapped,0,size_t(buf->GetDesc().Width));
            buf->Unmap(0,nullptr);
        };
        for(unsigned i=0;i<=6;++i) {
            auto& batch=i==6 ? screen_pool(ctx) : *pool[i];
            touch(batch.target.upload);
            touch(batch.depthTarget.upload);
            touch(batch.vb);
            for(auto& surface:batch.textures) touch(surface.upload);
        }
        return 1;
    } catch (...) { return 0; }
}

static LARGE_INTEGER scan_exit;
static long long outside;
extern "C" void forest_scan(int entering) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    // Separate time between command buffers from work inside the renderer.
    // Reuse the existing counters and log only unusually long intervals.
    static LARGE_INTEGER begin, hz;
    if(!hz.QuadPart) QueryPerformanceFrequency(&hz);
    const auto previous=entering ? scan_exit.QuadPart : begin.QuadPart;
    const auto ticks=t.QuadPart-previous;
    if(entering) {
        begin=t;
        if(previous) outside+=ticks;
    } else scan_exit=t;
    if(previous && hz.QuadPart && ticks>=hz.QuadPart/5)
        fprintf(stderr,"[pacing] tick=%llu %s_ms=%.1f\n",GetTickCount64(),
                entering ? "between_buffers" : "process_buffer",ticks*1000.0/hz.QuadPart);
}
extern "C" void forest_pacing(unsigned sample,unsigned flip) {
    static LARGE_INTEGER times[180],hz;
    static long long gaps[180],waits[180];
    static unsigned first;
    if(sample==1) { QueryPerformanceFrequency(&hz); first=flip; }
    if(!sample || sample>180) return;
    QueryPerformanceCounter(times+sample-1);
    gaps[sample-1]=outside;
    waits[sample-1]=forest_context().fenceTicks;
    if(flip!=first+sample-1) abort();
    if(sample==180) {
        auto& ctx=forest_context();
        fprintf(stderr,"[steady] frequency=%lld completed=%llu blocked=%llu\n",hz.QuadPart,ctx.serial,ctx.blocked);
        for(unsigned i=1;i<180;i++)
            fprintf(stderr,"[cost] %u %lld %lld\n",i+1,gaps[i]-gaps[i-1],waits[i]-waits[i-1]);
        for(unsigned i=1;i<180;i++)
            fprintf(stderr,"[interval] %u %lld\n",i+1,times[i].QuadPart-times[i-1].QuadPart);
    }
}
