// Same-target releases serialize at guest observation. Only independent
// state decoding can overlap until the color and depth planes are published.
struct ReleaseFlight {
    bool arm=false, pending=false;
    UINT64 ticket=0, last=0;
    Context* owner=nullptr;
    Surface *rt=nullptr,*zt=nullptr;
    UINT *color=nullptr,*depth=nullptr;
    unsigned queued=0, ready=0;
#ifdef TA_VERIFY_ASYNC
    bool compare=false;
    UINT reference[2][640*464];
#endif
    void enqueue(Context& ctx,Surface& c,Surface& z,UINT* dst,UINT* dep){
        if(pending || ctx.serial<=last || ctx.serial!=ctx.transferSerial)
            throw std::runtime_error("release ordering");
        owner=&ctx; ticket=ctx.serial; rt=&c; zt=&z; color=dst; depth=dep;
        pending=true; ++queued;
    }
    void retire(){
        if(!pending || ticket!=owner->serial) throw std::runtime_error("release ticket");
        ready+=owner->fence->GetCompletedValue()>=ticket;
#ifdef TA_RELEASE_COST
        auto startWait=owner->fenceTicks;
#endif
        owner->finish();
#if defined(TA_RELEASE_COST) && !defined(TA_SCHEDULE_COST)
        if(liveFlip>=2500){
            UINT64* q;
            check(owner->ticks->Map(0,nullptr,reinterpret_cast<void**>(&q)));
            LARGE_INTEGER hz;
            QueryPerformanceFrequency(&hz);
            double us=1e6/owner->frequency;
            fprintf(stderr,"[release-cost] %u %.2f %.2f %.2f %.2f\n",liveFlip,
                us*(q[0]-q[2]),us*(q[1]-q[0]),us*(q[3]-q[1]),
                1e6*(owner->fenceTicks-startWait)/hz.QuadPart);
#ifdef TA_DRAW_COST
            owner->reportGroup(q);
#endif
            owner->ticks->Unmap(0,nullptr);
        }
#endif
        LARGE_INTEGER a,b;
        QueryPerformanceCounter(&a);
        rt->unpack(color,2560);
        zt->unpack(depth,2560,true);
        QueryPerformanceCounter(&b);
        owner->unpackTicks+=b.QuadPart-a.QuadPart;
#ifdef TA_VERIFY_ASYNC
        if(compare){
            for(unsigned y=0;y<464;y++)
                if(memcmp(color+640*y,reference[0]+640*y,2432) ||
                   memcmp(depth+640*y,reference[1]+640*y,2432))
                {
#ifdef TA_TARGET_REGIONS
                    for(unsigned x=0;x<608;x++){
                        unsigned i=640*y+x;
                        if(color[i]==reference[0][i] && depth[i]==reference[1][i]) continue;
                        fprintf(stderr,"[plane-fault] flip=%u xy=%u,%u reuse=%d,%d color=%08x/%08x depth=%08x/%08x\n",
                            liveFlip,x,y,rt->reused,zt->reused,color[i],reference[0][i],depth[i],reference[1][i]);
                        break;
                    }
#endif
                    throw std::runtime_error("async plane mismatch");
                }
#ifdef TA_TARGET_REGIONS
            fprintf(stderr,"[plane-match] flip=%u reuse=%d,%d\n",liveFlip,rt->reused,zt->reused);
#endif
            fprintf(stderr,"[async-match] flip=%u ticket=%llu\n",liveFlip,ticket);
            compare=false;
        }
#endif
        last=ticket; pending=false;
        if(queued%1000==0) fprintf(stderr,"[async] flip=%u queued=%u ready=%u\n",liveFlip,queued,ready);
    }
};
static ReleaseFlight flight;
extern "C" void forest_arm(int enabled){flight.arm=enabled!=0;}
#ifdef TA_CROSS_POLL
extern "C" int forest_fence_ready(void){
    return flight.pending && flight.owner->fence->GetCompletedValue()>=flight.ticket;
}
#endif
extern "C" int forest_pending(void){return flight.pending;}
extern "C" int forest_retire(void){
    try{flight.retire();return 1;}
    catch(const std::exception& e){fprintf(stderr,"[async-error] %s\n",e.what());return 0;}
    catch(...){return 0;}
}
