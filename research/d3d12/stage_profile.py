"""Optional stage profiling for the isolated live diagnostic."""
def once(src, key, replacement):
    if src.count(key)!=1:
        raise ValueError(key)
    return src.replace(key,replacement)

def instrument(kernel,here,out,lean=False,stalls=False,buffered=False,transfers=False,audit=False):
    bridge=(here/"bridge.cpp").read_text()
    header=(here/"forest.h").read_text()
    gpu=(here/"projective.hpp").read_text()
    timers=r'''
#include <windows.h>
#include <cstdio>
#include <cstdlib>
static thread_local struct Profile {
    long long last, ticks[24];
    unsigned current, calls[24];
    double upload, download;
    long long gap;
} prof;
extern "C" unsigned stage_enter(unsigned next) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    unsigned old=prof.current;
    if (old==0 && t.QuadPart-prof.last>prof.gap) prof.gap=t.QuadPart-prof.last;
    prof.ticks[old]+=t.QuadPart-prof.last;
    prof.last=t.QuadPart;
    prof.current=next;
    ++prof.calls[next];
    return old;
}
static thread_local struct Key { const char* name; unsigned calls; long long ticks; } keys[64];
extern "C" void option_end(unsigned prev, const char *name) {
    unsigned which=prof.current;
    auto start=prof.ticks[which];
    stage_enter(prev);
    for (auto& k:keys) {
        if (!k.name) k.name=name;
        if (k.name==name) {
            k.calls++;
            k.ticks+=prof.ticks[which]-start;
            return;
        }
    }
    abort();
}
extern "C" long long solid_ticks(void) { return prof.ticks[5]+prof.ticks[6]; }
extern "C" long long blend_ticks(void) { return prof.ticks[4]; }
extern "C" double blend_ms(long long delta) {
    LARGE_INTEGER f; QueryPerformanceFrequency(&f); return delta*1000./f.QuadPart;
}
extern "C" void stage_report(unsigned sample) {
    LARGE_INTEGER freq;
    QueryPerformanceFrequency(&freq);
    stage_enter(20);
    static thread_local ULONG64 cycles;
    ULONG64 now=0;
    if (!QueryThreadCycleTime(GetCurrentThread(),&now)) abort();
    if (sample>1) fprintf(stderr,"[stall] frame=%u gap=%.5f mcycles=%.4f\n",sample,1000.*prof.gap/freq.QuadPart,(now-cycles)*1e-6);
    cycles=now;
    if (sample>1) {
        const char* names[]={"outside","geometry","vertex","setup","blend","opaque","other",
            "collect","guest_in","record","pack","submit","wait","unpack","guest_out","present","clear","capture","material","config","dispatch","options","gather","clip"};
        fprintf(stderr,"[stages] frame=%u thread=%lu",sample,GetCurrentThreadId());
        for (unsigned i=0;i<24;++i)
            fprintf(stderr," %s=%.5f",names[i],1000.*prof.ticks[i]/freq.QuadPart);
        fprintf(stderr," upload=%.5f download=%.5f submits=%u vp=%u\n",
                prof.upload,prof.download,prof.calls[12],prof.calls[2]);
    }
    for (auto& k:keys) {
        if (sample>1 && k.calls)
            fprintf(stderr,"[lookup] frame=%u name=%s calls=%u ms=%.6f\n",sample,k.name,k.calls,1000.*k.ticks/freq.QuadPart);
        k={};
    }
    auto last=prof.last;
    prof={};
    prof.last=last; prof.current=20;
}
'''
    kernel='extern void option_end(unsigned,const char*); extern unsigned stage_enter(unsigned);\nextern void stage_report(unsigned);\n'+kernel
    kernel=kernel.replace('getenv("','timed_option("')
    kernel=once(kernel,'#include <stdlib.h>', '''#include <stdlib.h>
static char *timed_option(const char *name) {
    unsigned prev=stage_enter(21);
    char *value=getenv(name);
    option_end(prev,name);
    return value;
}''')
    entry='void nv2a_pb_exec_method(uint32_t subch, uint32_t method, uint32_t param)'
    kernel=once(kernel,entry,'static '+entry.replace('nv2a_pb_exec_method','dispatch_body'))
    kernel+='\n'+entry+''' {
        unsigned prev=stage_enter(20);
        dispatch_body(subch,method,param);
        stage_enter(prev);
    }
'''
    header=header.replace('getenv("','forest_option("')
    header='''static char *forest_option(const char *name) {
    unsigned prev=stage_enter(19);
    char *value=getenv(name);
    option_end(prev,name);
    return value;
}
'''+header
    header=once(header,'    const float *xy[]={a,b,c};','    unsigned old_stage=stage_enter(22); const float *xy[]={a,b,c};')
    header=once(header,'    return forest.enabled && !forest.paired;', '    stage_enter(old_stage); return forest.enabled && !forest.paired;')
    for i,key in enumerate(['raster_batch();','forest_raster(a,b,c,argb,uv,reciprocal_w,depth,zeta,colors);',
        'forest_begin(projective,zeta);','forest_end(zeta);','clear_surface(param);',
        'xbox_FramebufferWindowPresent(dma_resolve(s_gpu.drawn_offset),\n                                          s_gpu.drawn_pitch);']):
        n=[1,3,7,7,16,15][i]
        kernel=once(kernel,key,'{unsigned prev=stage_enter(%d); '%n+key+' stage_enter(prev);}')
    kernel=once(kernel,'static int run_vertex_program(', 'static int timed_vertex_body(')
    kernel=once(kernel,'static void texcoord_to_texel(','''static int run_vertex_program(uint32_t index,Nv2aVertexOutput *output) {
        unsigned prev=stage_enter(2);
        int ok=timed_vertex_body(index,output);
        stage_enter(prev);
        return ok;
    }
static void texcoord_to_texel(''')
    key='    for (y = miny; y < maxy; y++) {'
    kernel=once(kernel,key,'    unsigned before_pixels=stage_enter(s_gpu.blend_enable ? 4 : reciprocal_w ? 5 : 6);\n'+key)
    kernel=once(kernel,'    s_gpu.tris_drawn++;','    stage_enter(before_pixels);\n    s_gpu.tris_drawn++;')
    kernel='extern long long solid_ticks(void); extern long long blend_ticks(void); extern double blend_ms(long long);\n'+kernel
    kernel=once(kernel,'{unsigned prev=stage_enter(1); raster_batch(); stage_enter(prev);}',r'''
    {
        long long start_blend=blend_ticks(), start_solid=solid_ticks();
        uint64_t old_depth=s_gpu.zeta_written;
        uint64_t before=s_gpu.pixels;
        uint64_t alpha0=s_projective_alpha_discards, reject0=s_gpu.zeta_rejected, pass0=s_gpu.zeta_passed;
        unsigned prev=stage_enter(1);
        raster_batch();
        stage_enter(prev);
        long long delta=blend_ticks()-start_blend;
        if (forest.sample && texture_stage(0)->color==0xf) {
            const Texture *t=texture_stage(0);
            fprintf(stderr,"[dxt5] frame=%u ms=%.6f writes=%llu depth=%llu size=%ux%u levels=%u mask=%u double=%d blend=%u alpha=%x ref=%u z=%x zw=%u idx=%u\n",
                forest.sample+1,blend_ms(solid_ticks()-start_solid+delta),
                (unsigned long long)(s_gpu.pixels-before),(unsigned long long)(s_gpu.zeta_written-old_depth),
                t->width,t->height,(t->format_word>>16)&15,s_gpu.sample_mask,
                nv2a_rc_is_double_modulate(&s_gpu.combiner),s_gpu.blend_enable,s_gpu.alpha_func,
                s_gpu.alpha_ref,s_gpu.depth_func,s_gpu.depth_write,s_gpu.idx_count);
        }
        if (forest.sample && delta) {
            const Texture *t=texture_stage(0);
            fprintf(stderr,"[fragments] frame=%u alpha=%llu reject=%llu pass=%llu ref=%x func=%x\n",forest.sample+1,
                (unsigned long long)(s_projective_alpha_discards-alpha0),(unsigned long long)(s_gpu.zeta_rejected-reject0),
                (unsigned long long)(s_gpu.zeta_passed-pass0),s_gpu.alpha_ref,s_gpu.alpha_func);
            fprintf(stderr,"[blend] frame=%u ms=%.5f pixels=%llu idx=%u tex=%ux%u fmt=%x mask=%x double=%d factors=%x/%x eq=%x depth=%d/%d alpha=%d control=%x shader=%x offset=%x\n",
                forest.sample+1,blend_ms(delta),(unsigned long long)(s_gpu.pixels-before),s_gpu.idx_count,
                t->width,t->height,t->color,s_gpu.sample_mask,nv2a_rc_is_double_modulate(&s_gpu.combiner),
                s_gpu.blend_sfactor,s_gpu.blend_dfactor,s_gpu.blend_equation,s_gpu.depth_enabled,s_gpu.depth_write,
                s_gpu.alpha_enabled,s_gpu.combiner.control,s_gpu.combiner.shader,t->offset);
        }
    }''')
    # Classify each nonempty submission by its actual flush site. A quiet
    # interval is only a candidate for reuse; it cannot exclude guest reads.
    import re
    def tagged(src, reasons):
        labels=iter(reasons)
        if src.count('forest_flush();')!=len(reasons):
            raise ValueError("Recheck flush sites")
        return re.sub(r'forest_flush\(\);',lambda m:'forest_flush("'+next(labels)+'");',src)
    kernel=tagged(kernel,['format','pitch','depth_handle','depth_offset','color_offset','clear','flip'])
    header=tagged(header,['screen_change','software_triangle','vertex_alias','screen_end','nonprojective','blend_state',
                           'unsupported','group_change','overlay','landmark','present'])
    header=header.replace('forest_flush(void)','forest_flush(const char *reason)')
    header=once(header,'static void forest_transfer(uint8_t *zeta,int publish);',r'''
static struct {
    unsigned frame, offset, loops, clears;
    const uint8_t *depth;
    uint64_t pixels, writes;
} residency;
static void forest_transfer(uint8_t *zeta,int publish);''')
    kernel=once(kernel,'    unsigned before_pixels=', '    residency.loops++;\n    unsigned before_pixels=')
    kernel=once(kernel,'stage_enter(16); clear_surface(param);','stage_enter(16); residency.clears++; clear_surface(param);')
    header=once(header,'    if (!forest.batches) { screen.mode=0; return; }',r'''
    if (!forest.batches) { screen.mode=0; return; }
    unsigned frame=forest.sample+1;
    unsigned dst=screen.mode ? screen.dst : forest.offset;
    const uint8_t *depth=screen.mode ? NULL : forest.zeta;
    if (forest.sample && forest.enabled) {
        int same=residency.frame==frame && residency.offset==dst;
        fprintf(stderr,"[resident] frame=%u cause=%s mode=%u tex=%u nextfmt=%x batches=%u same=%d pair=%d loops=%u clears=%u writes=%d bytes=%u\n",
            frame,reason,screen.mode ? screen.mode : forest.blend,forest.draw.texture_width,
            texture_stage(0)->color,forest.batches,same,same && depth && depth==residency.depth,
            residency.loops,residency.clears,s_gpu.pixels!=residency.pixels || s_gpu.zeta_written!=residency.writes,
            forest.draw.width*forest.draw.height*(depth ? 16 : 8));
    }
    residency.frame=frame; residency.offset=dst; residency.depth=depth;
    residency.loops=residency.clears=0;
    residency.pixels=s_gpu.pixels; residency.writes=s_gpu.zeta_written;''')
    for step,copy in [(8,'memcpy(forest.planes[0]+y*w,dst+y*pitch,w*4);'),
                      (14,'memcpy(dst+y*pitch,forest.planes[0]+y*w,w*4);')]:
        key='for (unsigned y=0;y<h;++y) '+copy
        header=once(header,key,'{ unsigned old=stage_enter(%d); '%step+key+' stage_enter(old); }')
    header=once(header,'    unsigned slot=0;', '    unsigned prior=stage_enter(18); unsigned slot=0;')
    header=once(header,'forest.slots[forest.batches]=slot;', 'forest.slots[forest.batches]=slot; stage_enter(prior);')
    header=once(header,'    ++forest.sample;', '    ++forest.sample; stage_report(forest.sample); stage_enter(17);')
    header=once(header,'        fclose(f);\n    }','        fclose(f);\n    }\n    stage_enter(20);')
    header=once(header,'if (!forest.paired) forest_transfer(zeta,0);','if (!forest.paired) { unsigned prev=stage_enter(8); forest_transfer(zeta,0); stage_enter(prev); }')
    header=once(header,'    double us;','    unsigned prev=stage_enter(9); double us;')
    header=header.replace('double us=forest_submit','unsigned prev=stage_enter(9); double us=forest_submit')
    header=header.replace('forest.gpu_us+=us;', 'stage_enter(prev); forest.gpu_us+=us;')
    header=once(header,'forest_transfer(zeta,1);','stage_enter(14); forest_transfer(zeta,1); stage_enter(prev);')
    gpu=once(gpu,'HEAP_TYPE_TIMESTAMP, 2','HEAP_TYPE_TIMESTAMP, 4')
    gpu=once(gpu,'ticks = buffer(2*','ticks = buffer(4*')
    gpu=once(gpu,'    std::vector<UINT> z(depth ? d.width*d.height : 0);','    stage_enter(10);\n    std::vector<UINT> z(depth ? d.width*d.height : 0);')
    gpu=once(gpu,'    target.initialize(ctx, color);','    ctx.list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2);\n    target.initialize(ctx, color);')
    gpu=once(gpu,'    vb->Unmap(0, nullptr);','    vb->Unmap(0, nullptr); stage_enter(9);')
    gpu=once(gpu,'    list->ResolveQueryData(ctx.timestamps.Get(), D3D12_QUERY_TYPE_TIMESTAMP, 0, 2, ctx.ticks.Get(), 0);','')
    gpu=once(gpu,'    ctx.submit();','''    list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,3);
    list->ResolveQueryData(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,4,ctx.ticks.Get(),0);
    stage_enter(11);
    ctx.submit();
    stage_enter(13);''')
    gpu=once(gpu,'DWORD wait =','stage_enter(12); DWORD wait =')
    gpu=once(gpu,'CloseHandle(event);','stage_enter(11); CloseHandle(event);')
    gpu=once(gpu,'    UINT64 elapsed =','''    stage_enter(9);
    prof.upload+=1000.*(times[0]-times[2])/ctx.frequency;
    prof.download+=1000.*(times[3]-times[1])/ctx.frequency;
    UINT64 elapsed =''')
    # Compute reads mapped upload memory directly. Its timestamp covers those
    # reads. Time only the explicit output copy separately on the GPU.
    reduce=(here/"screen_reduce.hpp").read_text()
    reduce=once(reduce,'check(input->Map','stage_enter(10); check(input->Map')
    reduce=once(reduce,'input->Unmap(0,nullptr);','input->Unmap(0,nullptr); stage_enter(9);')
    reduce=once(reduce,'list->ResolveQueryData(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,2,',
        '''list->EndQuery(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,2);
        list->ResolveQueryData(ctx.timestamps.Get(),D3D12_QUERY_TYPE_TIMESTAMP,0,3,''')
    reduce=once(reduce,'ctx.submit();','stage_enter(11); ctx.submit(); stage_enter(13);')
    reduce=once(reduce,'UINT64 elapsed=','''stage_enter(9);
        prof.download+=1000.*(times[2]-times[1])/ctx.frequency;
        UINT64 elapsed=''')
    (out/"profile_reduce.hpp").write_text(reduce)
    bridge=once(bridge,'"screen_reduce.hpp"','"profile_reduce.hpp"')
    if buffered:
        # Save the same flip images after the last timed interval.
        start=header.index('        char path[1024];',header.index('if (forest.sample<=48)'))
        end=header.index('        fclose(f);',start)+len('        fclose(f);')
        header=header[:start]+r'''        static uint32_t images[48][464][608];
        const uint8_t *surface=(const uint8_t*)xbox_GetMemoryOffset()+base;
        for (unsigned y=0;y<464;++y)
            memcpy(images[forest.sample-1][y],surface+y*pitch,608*4);
        if (forest.sample==48) {
            for (unsigned i=0;i<48;++i) {
                char path[1024];
                snprintf(path,sizeof(path),"%s/frame-%03u.bgra",FOREST_OPTION(TA_FOREST_DIR),i+1);
                FILE *f=fopen(path,"wb");
                if (!f || fwrite(images[i],sizeof(images[i]),1,f)!=1 || fclose(f))
                    forest_fail("buffered image write");
            }
            fprintf(stderr,"[buffered] saved 48\n");
        }'''+header[end:]
    if transfers:
        from transfer_profile import add
        header,timers,bridge=add(here,out,header,timers,bridge,once,audit)
    (out/"profile_forest.h").write_text(header)
    (out/"profile_gpu.hpp").write_text(gpu)
    (out/"bridge.cpp").write_text(timers+bridge.replace("projective.hpp","profile_gpu.hpp"))
    key='unsigned count = nv2a_clip_triangle(vertices, bounds, clipped);'
    kernel='static unsigned clip_total, clip_rejected, clip_out;\n'+kernel
    kernel=once(kernel,key,'unsigned clip_prev=stage_enter(23); '+key+'''
    stage_enter(clip_prev);
    ++clip_total;
    if (count<3) ++clip_rejected; else clip_out+=count-2;''')
    key='forest_flip(dma_resolve(s_gpu.drawn_offset),s_gpu.drawn_pitch);'
    kernel=once(kernel,key,r'''if (forest.ready && forest.offset==dma_resolve(s_gpu.drawn_offset) && forest.pitch==s_gpu.drawn_pitch) {
                static uint64_t hits, misses;
                fprintf(stderr,"[geometry] frame=%u triangles=%u rejected=%u output=%u hits=%llu misses=%llu\n",forest.sample+1,clip_total,clip_rejected,clip_out,s_program_cache_hits-hits,s_program_cache_misses-misses);
                hits=s_program_cache_hits; misses=s_program_cache_misses;
                clip_total=clip_rejected=clip_out=0;
            }
            '''+key)
    if stalls:
        kernel=once(kernel,'if (forest.sample && texture_stage(0)->color==0xf)','if (0)')
        kernel=once(kernel,'if (forest.sample && delta)','if (forest.sample && delta && blend_ms(delta)>=0.05)')
    elif lean:
        for condition in ('forest.sample && texture_stage(0)->color==0xf','forest.sample && delta'):
            kernel=once(kernel,'if ('+condition+')','if (0)')
    return kernel.replace('"forest.h"','"profile_forest.h"')
