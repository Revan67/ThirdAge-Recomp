// One poll thread. Entries own completed GPU snapshots, never guest memory.
// Fixed layout only. A different view or an overlapping alias invalidates
// the old proof. CPU/other GPU writers are caught by Surface::matches.
extern "C" int forest_addresses(const UINT*,const UINT*,UINT*);
#ifdef TA_TARGET_WATCH
extern "C" void watch_acquire(const UINT*,UINT,UINT,UINT);
#endif
struct AddressTargets {
    static constexpr UINT64 span=463ull*2560+608*4;
    struct Slot {
        std::unique_ptr<Surface> surface;
        UINT address=0,flip=0;
        UINT64 age=0;
    } slots[2][4];
    UINT64 serial=0, hits[2]={}, cross[2]={}, attempts[2]={}, aliases=0;
    static bool overlap(UINT a,UINT b){
        return UINT64(a)<UINT64(b)+span && UINT64(b)<UINT64(a)+span;
    }
    Slot& bind(Context& ctx,UINT plane,UINT addr){
        Slot* best=&slots[plane][0];
        for(auto& slot:slots[plane]){
            if(slot.age && slot.address==addr) return slot;
            if(slot.age<best->age) best=&slot;
        }
        if(!best->surface){
            if(plane) best->surface=std::make_unique<Surface>(ctx,608,464,DXGI_FORMAT_D24_UNORM_S8_UINT,
                D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL,D3D12_RESOURCE_STATE_DEPTH_WRITE);
            else best->surface=std::make_unique<Surface>(ctx,608,464,DXGI_FORMAT_B8G8R8A8_UNORM,
                D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET,D3D12_RESOURCE_STATE_RENDER_TARGET);
        }
        best->address=addr;
        best->surface->published=false;
        best->age=0;
        return *best;
    }
    struct Pair {
        Surface *color=nullptr,*depth=nullptr;
        bool prior[2]={};
        UINT flip=0;
    };
    Pair acquire(Context& ctx,const UINT* c,const UINT* z){
        UINT key[3];
        if(!forest_addresses(c,z,key) || overlap(key[0],key[1]) ||
           UINT64(key[0])+span>(1ull<<32) || UINT64(key[1])+span>(1ull<<32)) return {};
        if(flight.pending) throw std::runtime_error("target reuse before retirement");
        for(unsigned i=0;i<2;i++) for(auto& slot:slots[i]){
            if(slot.age && slot.address!=key[i] &&
               (overlap(slot.address,key[0]) || overlap(slot.address,key[1]))){
                slot.age=0;
                slot.surface->published=false;
                ++aliases;
            }
        }
        Pair pair;
        pair.flip=key[2];
        ++serial;
        for(unsigned i=0;i<2;i++){
            auto& slot=bind(ctx,i,key[i]);
            pair.prior[i]=slot.age && slot.flip!=pair.flip && slot.surface->published;
#ifdef TA_TARGET_WATCH
            watch_acquire(i?z:c,pair.flip,pair.prior[i],i);
#endif
            attempts[i]+=pair.prior[i];
            slot.age=serial;
            slot.flip=pair.flip;
            (i ? pair.depth : pair.color)=slot.surface.get();
        }
#ifdef TA_PROVED_CLEAR
        pair.color->priorFlip=pair.prior[0];
        pair.depth->priorFlip=pair.prior[1];
#endif
        return pair;
    }
    void record(const Pair& p){
        if(!p.color) return;
        for(unsigned i=0;i<2;i++){
            bool reused=(i?p.depth:p.color)->reused;
            hits[i]+=reused;
            cross[i]+=reused && p.prior[i];
        }
        if(serial%256==0)
            fprintf(stderr,"[address-targets] %u %llu %llu %llu %llu %llu %llu %llu %llu\n",
                p.flip,serial,hits[0],hits[1],attempts[0],attempts[1],cross[0],cross[1],aliases);
    }
};
