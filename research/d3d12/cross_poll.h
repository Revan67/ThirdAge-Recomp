// Only the NV2A acknowledgement thread may own this cursor.
// The producer's GET stays pinned until both guest planes and the release
// word are visible. A subsequent scan may only start at the private cursor.
extern int forest_pending(void);
extern int forest_fence_ready(void);
extern void forest_scan(int);
extern unsigned forest_decoded(void);
extern void forest_drain(void);
static struct {
    volatile uint32_t *reg;
    uint32_t start,end;
    unsigned carried,advanced,ready,blocked,overlap,decoded;
} held_get;

void publish_held_get(void){
    if(!held_get.reg) return;
    held_get.decoded+=forest_decoded()-held_get.overlap;
    MemoryBarrier();
    LONG prior=InterlockedCompareExchange((volatile LONG*)held_get.reg,
        (LONG)held_get.end,(LONG)held_get.start);
    if((uint32_t)prior!=held_get.start){
        fprintf(stderr,"[carry-error] DMA GET ownership changed\n");
        abort();
    }
    held_get.reg=NULL;
}

// A bounded follow-up poll. Never acknowledge idle, flip, probe the
// framebuffer or advance mirrors with a writeback outstanding.
static void resume_scan(volatile uint32_t *put){
    held_get.overlap=forest_decoded();
    const uint32_t next=*put;
    if(forest_fence_ready()) ++held_get.ready;
    else if(*held_get.reg==held_get.start && !g_nv2a_ack_stop && next!=held_get.end){
        ++held_get.advanced;
        volatile uint32_t *get=held_get.reg;
        uint32_t start=held_get.end;
        uint32_t consumed=nv2a_pb_consume(start,next);
        // The first dependent method publishes the first cursor. Finish
        // any second ticket before acknowledging the follow-up snapshot.
        forest_scan(1);
        forest_drain();
        forest_scan(0);
        if(held_get.reg) abort();
        MemoryBarrier();
        if((uint32_t)InterlockedCompareExchange((volatile LONG*)get,
           (LONG)consumed,(LONG)start)!=start) abort();

    } else ++held_get.blocked;
    if(held_get.reg){
        forest_scan(1);
        forest_drain();
        forest_scan(0);
        if(held_get.reg) abort();
    }
    if(held_get.carried%1000==0)
        fprintf(stderr,"[carry] total=%u advanced=%u ready=%u waiting=%u decoded=%u\n",
            held_get.carried,held_get.advanced,held_get.ready,held_get.blocked,held_get.decoded);
}
