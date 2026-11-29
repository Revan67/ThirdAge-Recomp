/* LGPL-2.0-or-later. Research-overlay-only pre-ACK capture, never guest writes.
 * Requires apu_dsp.c definitions. Disabled without RECOMP_DSP_COMMAND_BUNDLE.
 * One pending command per process; bounded SG extents; no inferred RAM aliases.
 */
#pragma once
#ifdef _WIN32
typedef struct CommandBundle {
    uint32_t h[32], pram[2048];
    uint8_t low[0x4000], rings[0x3000], table[88];
    char path[1024];
} CommandBundle;
static DWORD WINAPI command_bundle_write(void *opaque)
{
    CommandBundle *b=opaque; FILE *f=fopen(b->path,"wb"); bool saved=false;
    if(f) {
        saved=fwrite(b->h,sizeof(b->h),1,f)==1 &&
            fwrite(b->pram,sizeof(b->pram),1,f)==1 &&
            fwrite(b->low,sizeof(b->low),1,f)==1 &&
            fwrite(b->rings,sizeof(b->rings),1,f)==1 &&
            fwrite(b->table,sizeof(b->table),1,f)==1;
        if(fclose(f)) saved=false;
    }
    fprintf(stderr,"[COMMAND-BUNDLE] command=%u cpu=%08X scratch810=%08X same-pointer=%u stable=%u saved=%d BEFORE compatibility ACK; NOT authentic DSP completion\n",
        b->h[5],b->h[4],b->h[8],b->h[9],b->h[10],saved);
    free(b);return 0;
}
static void command_capture_before_ack(MCPXAPUState *d,uint32_t address,uint32_t command)
{
    static bool attempted; static uint32_t observations;
    const char *path=getenv("RECOMP_DSP_COMMAND_BUNDLE");
    if(attempted || !path || !*path || !command) return;
    const char *skip=getenv("RECOMP_DSP_COMMAND_SKIP");
    if(observations++ < (skip?strtoul(skip,NULL,0):0)) return;
    attempted=true;
    CommandBundle *b=calloc(1,sizeof(*b));if(!b)return;
    if(strlen(path)>=sizeof(b->path) || !d->gp.dsp || !d->gp.dsp->bootstrap_loaded) { free(b);return; }
    strcpy(b->path,path);
    uint32_t table=d->regs[NV_PAPU_GPSADDR], max=d->regs[NV_PAPU_GPSMAXSGE];
    uint8_t *sg=dsp_resolve(d,table,sizeof(b->table),false);
    if(!sg || max<10) {free(b);return;}
    memcpy(b->table,sg,sizeof(b->table));
    bool ok=mcpx_dsp_sg_transfer(dsp_resolve,d,table,max,0,b->low,sizeof(b->low),false) &&
        mcpx_dsp_sg_transfer(dsp_resolve,d,table,max,0x8000,b->rings,sizeof(b->rings),false);
    if(!ok) {free(b);return;}
    uint32_t base=(uint32_t)b->table[0] | (uint32_t)b->table[1]<<8 |
        (uint32_t)b->table[2]<<16 | (uint32_t)b->table[3]<<24;
    uint8_t *physical=dsp_resolve(d,base+0x810,4,false);
    b->h[0]=0x31424344;b->h[1]=1;b->h[2]=d->ep_frame_div;
    b->h[3]=d->ep_frame_div%8;b->h[4]=address;b->h[5]=command;
    b->h[6]=table;b->h[7]=max;
    memcpy(&b->h[8],b->low+0x810,4);
    b->h[9]=physical==(uint8_t *)(d->ram_ptr+address);
    b->h[11]=base+0x810;b->h[12]=0x4000;b->h[13]=0x3000;
    memcpy(b->pram,d->gp.dsp->core.pram,sizeof(b->pram));
    /* Stable double-read is observation, not an atomicity claim: guest CPU
     * does not share this APU lock. Record mismatches; never retry/delay ACK. */
    uint8_t low_again[0x4000],rings_again[0x3000];
    b->h[10]=mcpx_dsp_sg_transfer(dsp_resolve,d,table,max,0,low_again,sizeof(low_again),false) &&
        mcpx_dsp_sg_transfer(dsp_resolve,d,table,max,0x8000,rings_again,sizeof(rings_again),false) &&
        !memcmp(low_again,b->low,sizeof(low_again)) && !memcmp(rings_again,b->rings,sizeof(rings_again)) &&
        !memcmp(sg,b->table,sizeof(b->table)) && *(uint32_t *)(d->ram_ptr+address)==command;
    HANDLE thread=CreateThread(NULL,0,command_bundle_write,b,0,NULL);
    if(thread)CloseHandle(thread);else free(b);
}
#endif
