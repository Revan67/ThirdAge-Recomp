// The poll thread owns the command and the submitting queue. Resolve only
// DMA metadata while the queue runs. Publication still follows readback.
static __declspec(thread) struct {
    uint32_t handle,offset,instance,physical;
    int pending,valid;
} release_work;
static int resolve_release(uint32_t *instance,uint32_t *physical) {
    uintptr_t m=(uintptr_t)xbox_GetMemoryOffset();
    const uint32_t *ramin=(const uint32_t*)(m+0xFD700000u);
    uint32_t ramht=*(volatile uint32_t*)(m+0xFD002210u);
    uint32_t channel=*(volatile uint32_t*)(m+0xFD003204u)&31u;
    return nv2a_dma_instance(ramin,0x100000,ramht,release_work.handle,channel,instance) &&
        nv2a_dma_release_address(ramin+*instance/4,release_work.offset,XBOX_CONTIG_SIZE,physical);
}
static void release_begin(uint32_t handle,uint32_t offset) {
    release_work.handle=handle; release_work.offset=offset; release_work.pending=1;
}
void resolve_pending_release(void) {
    if(!release_work.pending) return;
    release_work.valid=resolve_release(&release_work.instance,&release_work.physical);
    release_work.pending=0;
}
static int release_end(uint32_t *instance,uint32_t *physical) {
    int overlapped=!release_work.pending;
    resolve_pending_release();
    *instance=release_work.instance; *physical=release_work.physical;
    if(overlapped){
        static unsigned count;
        if(++count==1 || count%10000==0) fprintf(stderr,"[dma-overlap] %u\n",count);
        uint32_t i,p;
        int ok=resolve_release(&i,&p);
        if(ok!=release_work.valid || (ok && (i!=*instance || p!=*physical)))
            return resolve_release(instance,physical);
    }
    return release_work.valid;
}
