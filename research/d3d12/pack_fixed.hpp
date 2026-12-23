// Merge only adjacent fixed inputs with the same material and PSO.
// Never modify the collector's indices (also used by the reference draw).
struct PackedRuns {
    unsigned counts[2048];
#ifdef TA_GROUP_RUNS
    unsigned char route[2048];
    // A short sequence of fully inside triangles can also use the full
    // clip pipeline. Only join contiguous fixed draws in the same slot.
    void choose(UINT n,const UINT* slots){
        const auto* r=liveStream.ranges;
        for(UINT i=0;i<n;){
            if(!r[i].count || r[i].fixed!=2){
                route[i]=r[i].fixed;
                ++i;
                continue;
            }
            UINT begin=i,indices=0;
            while(i<n && slots[i]==slots[begin] && r[i].count && r[i].fixed==2)
                indices+=r[i++].count;
            const bool left=begin && slots[begin-1]==slots[begin] && r[begin-1].count && r[begin-1].fixed==1;
            const bool right=i<n && slots[i]==slots[begin] && r[i].count && r[i].fixed==1;
            // Bound added GS work. A bridge between two clipped runs
            // avoids two pipeline changes instead of one.
            memset(route+begin,indices<=3u*(48u*left+48u*right) ? 1 : 2,i-begin);
        }
    }
#endif
    void build(UINT batches,const UINT* slots,uint16_t* output){
        static unsigned long long original,packed,mixed,mergedMixed;
        static unsigned calls;
#ifdef TA_GROUP_RUNS
        choose(batches,slots);
#endif
        unsigned head=0;
        for(unsigned j=0;j<batches;j++){
            const LiveRange& r=liveStream.ranges[j];
            counts[j]=r.count;
            if(!r.count || !r.fixed){
#ifdef TA_REUSE_SLOT
                if(r.count) memcpy(output+r.first,liveStream.indices+r.first,r.count*2);
#endif
                head=j;continue;
            }
            ++original;
            mixed+=r.fixed==1;
            const LiveRange& h=liveStream.ranges[head];
            if(j!=head && h.count &&
#ifdef TA_GROUP_RUNS
               route[head]==route[j] &&
#else
               h.fixed==r.fixed &&
#endif
               slots[head]==slots[j] &&
               r.first==h.first+counts[head] && r.base>=h.base && (r.base-h.base)%3==0){
                unsigned offset=(r.base-h.base)/3;
                const uint16_t* src=liveStream.indices+r.first;
                unsigned k=0;
                while(k<r.count && offset+src[k]<65535) ++k;
                if(k==r.count){
                    for(k=0;k<r.count;k++) output[r.first+k]=uint16_t(offset+src[k]);
                    counts[head]+=r.count;
                    counts[j]=0;
                    mergedMixed+=r.fixed==1;
                    continue;
                }
            }
#ifdef TA_REUSE_SLOT
            memcpy(output+r.first,liveStream.indices+r.first,r.count*2);
#endif
            head=j;
            ++packed;
        }
        if(++calls%1000==0)
            fprintf(stderr,"[pack] flip=%u total=%llu packed=%llu mixed=%llu mergedMixed=%llu\n",
                    liveFlip,original,packed,mixed,mergedMixed);
    }
};
