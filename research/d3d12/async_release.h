extern void forest_arm(int);
extern int forest_pending(void);
extern int forest_retire(void);
static struct {
    unsigned pending,value,decoded,count,poll,alias;
    uintptr_t color,depth,word;
} deferred;
#ifdef TA_CROSS_POLL
unsigned forest_decoded(void){return deferred.decoded;}
#endif
void forest_drain(void){
    if(!deferred.pending) return;
    uint32_t i,p;
    if(!forest_retire() || !release_end(&i,&p) ||
        deferred.word!=(uintptr_t)xbox_GetMemoryOffset()+XBOX_CONTIG_BASE+p)
        forest_fail("async completion or mapping changed");
    MemoryBarrier();
    *(volatile uint32_t*)deferred.word=deferred.value;
    deferred.pending=0;
#ifdef TA_CROSS_POLL
    extern void publish_held_get(void);
    publish_held_get();
#endif
    if(++deferred.count%1000==0)
        fprintf(stderr,"[retired] count=%u state=%u poll=%u alias=%u\n",deferred.count,deferred.decoded,deferred.poll,deferred.alias);
}
void forest_end_scan(void){
    if(deferred.pending) ++deferred.poll;
#ifndef TA_CROSS_POLL
    forest_drain();
#endif
}
void forest_stream_guard(uintptr_t word){
    if(deferred.pending && (word==deferred.word || word-deferred.color<464*2560 ||
                             word-deferred.depth<464*2560)){ ++deferred.alias; forest_drain(); }
}
static void before_method(unsigned channel,unsigned method){
    if(!deferred.pending) return;
    // These setters touch only future clear state. CLEAR_SURFACE (1D94)
    // and the progress write on channel 5 still retire first.
    if(!channel && (method==NV097_SET_COLOR_CLEAR_VALUE ||
                    method==NV097_SET_CLEAR_RECT_HORIZONTAL ||
                    method==NV097_SET_CLEAR_RECT_VERTICAL ||
                    (method>=0x680 && method<0x6c0) ||
                    (method>=0xa20 && method<0xa30) ||
                    (method>=0xb00 && method<0xc00) ||
                    (method>=0x1b00 && method<=0x1bfc))){
        ++deferred.decoded;
        return;
    }
    // Bound the trace to compact cumulative method counts.
    static unsigned counts[8][2048],methods;
    if(channel<8 && method<8192){
        unsigned n=++counts[channel][method>>2];
        if(n==100 || n%2000==0)
            fprintf(stderr,"[async-stop] ch=%u method=%04x hits=%u methods=%u retired=%u\n",
                    channel,method,n,methods,deferred.count);
        ++methods;
    }
    forest_drain();
}
