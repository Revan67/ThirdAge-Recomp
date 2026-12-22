"""Extra per-submit measurements, generated only for isolated --profile builds."""
def add(here,out,header,timers,bridge,once,audit):
    timers+=r'''
static thread_local Profile prior;
extern "C" void transfer_begin(void) {
    stage_enter(prof.current);
    prior=prof;
}
extern "C" void transfer_end(unsigned frame,const char* label,unsigned bytes) {
    stage_enter(prof.current);
    if(prof.calls[12]!=prior.calls[12]+1) abort();
    if(frame<2 || frame>48) return;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    fprintf(stderr,"[transfer] frame=%u label=%s bytes=%u",frame,label,bytes);
    for(unsigned i=8;i<=14;i++)
        fprintf(stderr," t%u=%.6f",i,1000.*(prof.ticks[i]-prior.ticks[i])/hz.QuadPart);
    fprintf(stderr," up=%.6f down=%.6f\n",prof.upload-prior.upload,prof.download-prior.download);
}
'''
    header='extern void transfer_begin(void); extern void transfer_end(unsigned,const char*,unsigned);\n'+header
    header=once(header,'    unsigned frame=forest.sample+1;',r'''    transfer_begin();
    unsigned frame=forest.sample+1;''')
    header=once(header,'        if (forest.enabled) screen_publish();',r'''        if (forest.enabled) screen_publish();
        transfer_end(frame,screen.mode==3?"reduce":screen.mode==4?"add":screen.mode==5?"alpha":"flat",
                     forest.draw.width*forest.draw.height*8);''')
    key='    uint8_t *zeta=forest.zeta;'
    header=once(header,key,key+r'''
    const char *group=forest.blend==2 ? (forest.draw.depth_write?"BC2write":"BC2read") : reason;''')
    key='stage_enter(14); forest_transfer(zeta,1); stage_enter(prev);'
    header=once(header,key,key+'\n            transfer_end(frame,group,608*464*16);')
    depth=(here/'depth_mask.h').read_text()
    cpp=(here/'depth_mask.hpp').read_text()
    key='    if (!forest_depth_mask(zeta,args,depth_bits)) forest_fail("depth dispatch");'
    depth=once(depth,key,'''    transfer_begin();
    unsigned prev=stage_enter(9);
'''+key+'''
    stage_enter(prev);
    transfer_end(forest.sample+1,t->color==0xb?"maskB":"maskC",640*464*4+20*464*4);''')
    cpp=once(cpp,'check(input->Map','stage_enter(10); check(input->Map')
    cpp=once(cpp,'input->Unmap(0,nullptr);','input->Unmap(0,nullptr); stage_enter(9);')
    cpp=once(cpp,'ctx.submit();','stage_enter(11); ctx.submit(); stage_enter(13);')
    if audit:
        # Measure equality separately from timing. One previous guest plane per
        # type. Ignore padding and compare only the 608 x 464 renderer extent.
        header=once(header,'static void screen_publish(void)',r'''
static struct {
    unsigned frame,valid,offset;
    const void *depth;
    uint32_t color[464][608], z[464][608], tiny[256][256];
    unsigned tinyFrame, tinyOffset;
} history;
static int unchanged(unsigned p,const void *data,unsigned pitch) {
    if (history.frame!=forest.sample+1 || !(history.valid & (1u<<p))) return 0;
    for(unsigned y=0;y<464;y++)
        if(memcmp((const uint8_t*)data+pitch*y,p?history.z[y]:history.color[y],608*4)) return 0;
    return 1;
}
static void remember(unsigned p,const void *data,unsigned pitch) {
    if (history.frame!=forest.sample+1) history.valid=0;
    history.frame=forest.sample+1;
    history.valid|=1u<<p;
    for(unsigned y=0;y<464;y++)
        memcpy(p?history.z[y]:history.color[y],(const uint8_t*)data+pitch*y,608*4);
}
static void screen_publish(void)''')
        depth=once(depth,'    transfer_begin();',r'''    fprintf(stderr,"[reuse] frame=%u group=mask%c z=%d color=0\n",forest.sample+1,t->color==0xb?'B':'C',
            history.depth==zeta && unchanged(1,zeta,2560));
    history.depth=zeta;
    remember(1,zeta,2560);
    transfer_begin();''')
        key='    if (!forest.paired) { unsigned prev=stage_enter(8); forest_transfer(zeta,0);'
        header=once(header,key,r'''    fprintf(stderr,"[reuse] frame=%u group=%s z=%d color=%d\n",frame,group,
        history.depth==zeta && unchanged(1,zeta,2560),
        history.offset==forest.offset && unchanged(0,(uint8_t*)xbox_GetMemoryOffset()+forest.offset,2560));
    history.depth=zeta; history.offset=forest.offset;
    '''+key)
        header=once(header,'transfer_end(frame,group,608*464*16);',r'''transfer_end(frame,group,608*464*16);
            remember(0,forest.planes[0],608*4); remember(1,forest.planes[1],608*4);''')
        key='    unsigned prev=stage_enter(9); double us;'
        header=once(header,key,r'''    fprintf(stderr,"[reuse] frame=%u group=screen%u z=0 color=%d source=%d\n",
        forest.sample+1,screen.mode,w==608 && history.offset==screen.dst && unchanged(0,dst,pitch),
        screen.mode==4 ? (history.tinyFrame==forest.sample+1 && history.tinyOffset==screen.src && !memcmp(history.tiny,src,sizeof(history.tiny))) : (screen.mode!=6 && history.offset==screen.src && forest.draw.texture_width==640 && unchanged(0,src,2560)));
    '''+key)
        header=once(header,'    stage_enter(prev); forest.gpu_us+=us;\n    { unsigned old=stage_enter(14); for (unsigned y=0;y<h;',r'''    if(w==608) { history.offset=screen.dst; remember(0,forest.planes[0],608*4); }
    else { history.tinyFrame=forest.sample+1; history.tinyOffset=screen.dst; memcpy(history.tiny,forest.planes[0],sizeof(history.tiny)); }
    stage_enter(prev); forest.gpu_us+=us;
    { unsigned old=stage_enter(14); for (unsigned y=0;y<h;''')
    (out/'transfer_depth.h').write_text(depth)
    (out/'transfer_depth.hpp').write_text(cpp)
    return header.replace('"depth_mask.h"','"transfer_depth.h"'),timers,bridge.replace('"depth_mask.hpp"','"transfer_depth.hpp"')
