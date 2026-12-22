"""Generate only the private chain3 command-consumer profiling objects."""
from stage_profile import once

def instrument(src,here,out,kernel,detail):
    declarations=r'''
unsigned host_stage(unsigned);
void host_sync(unsigned,unsigned,unsigned,unsigned);
void host_release(unsigned);
void host_flip(unsigned);
void host_note(unsigned,unsigned);
'''
    timers=r'''
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
typedef struct HostProfile {
    long long ticks[11],start;
    unsigned calls[11],kind,requests[2],busy[2],batches[2],released;
    long long syncwait[2];
    unsigned slots[16], methods[4], dest[4];
    unsigned long long inspected;
} HostProfile;
static __declspec(thread) HostProfile hprof;
unsigned host_stage(unsigned k) {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    unsigned prev=hprof.kind;
    hprof.ticks[prev]+=t.QuadPart-hprof.start;
    if(prev==10 && (k==4 || k==5)) hprof.syncwait[k-4]+=t.QuadPart-hprof.start;
    hprof.start=t.QuadPart;
    ++hprof.calls[k];
    hprof.kind=k;
    return prev;
}
void host_note(unsigned m,unsigned probes) {
    hprof.inspected+=probes;
    hprof.methods[m==0x1800 ? 0 : m==0x1808 ? 1 : m==0x1810 ? 2 : 3]++;
}
void host_sync(unsigned type,unsigned batches,unsigned mode,unsigned blend) {
    hprof.requests[type]++;
    if (batches) {
        hprof.busy[type]++;
        hprof.batches[type]+=batches;
        ++hprof.slots[8*type+(mode?mode:blend)];
    }
}
void host_release(unsigned physical) {
    if (hprof.released<4) hprof.dest[hprof.released]=physical;
    ++hprof.released;
}
static unsigned long long ft(FILETIME v) { return (unsigned long long)v.dwHighDateTime<<32 | v.dwLowDateTime; }
void host_flip(unsigned f) {
    static unsigned long long cpu,process,cycles;
    LARGE_INTEGER hz;
    QueryPerformanceFrequency(&hz);
    unsigned prev=host_stage(7);
    FILETIME begin,end,k,u;
    ULONG64 cur;
    QueryThreadCycleTime(GetCurrentThread(),&cur);
    GetThreadTimes(GetCurrentThread(),&begin,&end,&k,&u);
    unsigned long long thread=ft(k)+ft(u);
    GetProcessTimes(GetCurrentProcess(),&begin,&end,&k,&u);
    unsigned long long all=ft(k)+ft(u);
    if(f>1 && f<=48) {
        HostProfile *p=&hprof;
        const char *key[]={"poll","scan","exec","batch","idle","release","yield","capture","mirrors","inventory","fence"};
        fprintf(stderr,"[host] frame=%u tid=%lu cpu=%.4f process=%.4f cycles=%.4f",f,GetCurrentThreadId(),
            (thread-cpu)/10000.,(all-process)/10000.,(cur-cycles)/1e6);
        for(int i=0;i<11;i++) fprintf(stderr," %s=%.6f",key[i],1000.*p->ticks[i]/hz.QuadPart);
        fprintf(stderr," idleWait=%.6f releaseWait=%.6f",1000.*p->syncwait[0]/hz.QuadPart,1000.*p->syncwait[1]/hz.QuadPart);
        fprintf(stderr," idleN=%u idleFlush=%u idleBatches=%u releaseN=%u releaseFlush=%u releaseBatches=%u published=%u probes=%llu index=%u inline=%u arrays=%u other=%u yields=%u waits=%u samples=%u\n",
           p->requests[0],p->busy[0],p->batches[0],p->requests[1],p->busy[1],p->batches[1],p->released,p->inspected,
           p->methods[0],p->methods[1],p->methods[2],p->methods[3],p->calls[6],p->calls[10],p->calls[9]);
        fprintf(stderr,"[sync] frame=%u",f);
        for(int i=0;i<16;i++) if(p->slots[i]) fprintf(stderr," g%d=%u",i,p->slots[i]);
        fprintf(stderr,"\n");
    }
    cpu=thread; process=all; cycles=cur;
    long long t=hprof.start;
    memset(&hprof,0,sizeof(hprof)); hprof.start=t; hprof.kind=7;
    host_stage(prev);
}
'''
    mem=(src/'kernel/xbox_memory_layout.c').read_text()
    scan=(src/'kernel/nv2a_pb_scan.c').read_text()
    import sys
    pace='--pace' in sys.argv
    for k,first,last in [(1,'uint32_t consumed = nv2a_pb_consume(old_get, submitted);',''),
                         (8,'fence_mirrors_tick(pattern_trace_enabled);','framebuffer_probe_tick();'),
                         (6,'Sleep(0);','')]:
        if pace and k!=1: continue
        mem=once(mem,first,f'host_stage({k}); '+first)
        mem=once(mem,last or first,(last or first)+' host_stage(0);')
    scan=once(scan,'            s_seen[i].count++;','            host_note(method,i+1); s_seen[i].count++;')
    scan=once(scan,'    if (s_seen_count >= PB_MAX_METHODS)', '    host_note(method,s_seen_count);\n    if (s_seen_count >= PB_MAX_METHODS)')
    if detail:
        scan=once(scan,'    note(subch, method);','    host_stage(9); note(subch, method); host_stage(1);')
    else:
        # Non-periodic 1/128 sample avoids timing every inventory call.
        scan=once(scan,'    note(subch, method);',r'''    static uint32_t seed=0x67ab3519;
    seed=seed*1664525u+1013904223u;
    int timed=seed<0x02000000u;
    if(timed) host_stage(9);
    note(subch,method);
    if(timed) host_stage(1);''')
    scan=once(scan,'if (s_exec_enabled) nv2a_pb_exec_method(subch, method, param);',
              'if (s_exec_enabled) { host_stage(2); nv2a_pb_exec_method(subch, method, param); host_stage(1); }')
    if pace:
        # Combine scan + dispatch to avoid two clock reads per method.
        scan=(src/'kernel/nv2a_pb_scan.c').read_text()
        scan=once(scan,'static void stream_method(', '#include "indexed_note.h"\nstatic void stream_method(')
        scan=once(scan,'    note(subch, method);','    pb_fast(subch, method);')
        timers=timers.replace('"inventory"','"setup"').replace('f<=48','f<=240').replace('"yield"','"texalloc"').replace('"mirrors"','"depthinit"').replace('"poll"','"outside"').replace('"exec"','"trilog"')
    if '--inventory-replay' in sys.argv:
        declarations+='void record_flip(unsigned);\n'
        timers='void record_flip(unsigned);\n'+timers.replace('    cpu=thread;', '    record_flip(f); cpu=thread;')
        scan=once(scan,'static int s_seen_count;',r'''static int s_seen_count;
static uint32_t recorded[6000000][2], cursor, recording, initial[4096][3], used;
void record_flip(unsigned f) {
    if(f==1) {
        used=s_seen_count; memcpy(initial,s_seen,sizeof(initial)); recording=1;
    }
    if(f==48) {
        recording=0;
        char path[1024];
        snprintf(path,sizeof(path),"%s/inventory.bin",getenv("TA_FOREST_DIR"));
        FILE *file=fopen(path,"wb");
        uint32_t header[3]={used,s_seen_count,cursor};
        if(!file || !fwrite(header,sizeof(header),1,file) || !fwrite(initial,sizeof(initial),1,file)
            || !fwrite(s_seen,sizeof(s_seen),1,file) || fwrite(recorded,sizeof(recorded[0]),cursor,file)!=cursor
            || fclose(file)) abort();
    }
}''')
        key='    Nv2aPushStream *stream = (Nv2aPushStream *)context;'
        scan=once(scan,key,key+'''
    if(recording) {
        if(cursor>=6000000) abort();
        recorded[cursor][0]=subch; recorded[cursor++][1]=method;
    }''')
    (out/'host_scan.c').write_text(declarations+scan)
    (out/'host_mem.c').write_text(declarations+mem)
    (out/'host_time.c').write_text(timers)
    kernel=declarations+kernel
    kernel=once(kernel,'    raster_batch();','    host_stage(3); raster_batch(); host_stage(2);')
    for i,event in enumerate(('case NV097_WAIT_FOR_IDLE:','case 0x1D70: {')):
        key=event+' if(forest.batches) ++forest.barriers; forest_flush();'
        kernel=once(kernel,key,event+f' host_sync({i},forest.batches,screen.mode,forest.blend); host_stage({4+i});'+key[len(event):]+' host_stage(2);')
    key='*(volatile uint32_t *)(memory + XBOX_CONTIG_BASE + physical) = param;'
    kernel=once(kernel,key,key+' host_release(physical);')
    h=(here/'forest.h').read_text()
    h=once(h,'    ++forest.sample;','    ++forest.sample; host_flip(forest.sample); unsigned old_stage=host_stage(7);')
    h=once(h,'        fclose(f);\n    }','        fclose(f);\n    }\n    host_stage(old_stage);')
    (out/'host_forest.h').write_text(h)
    gpu=(here/'projective.hpp').read_text()
    gpu=once(gpu,'DWORD wait =','unsigned old=host_stage(10); DWORD wait =')
    gpu=once(gpu,'CloseHandle(event);','host_stage(old); CloseHandle(event);')
    (out/'host_gpu.hpp').write_text('extern "C" unsigned host_stage(unsigned);\n'+gpu)
    (out/'bridge.cpp').write_text((here/'bridge.cpp').read_text().replace('"projective.hpp"','"host_gpu.hpp"'))
    if pace:
        # Charge nested execution back to the scanner after batch or guest sync.
        kernel=kernel.replace('host_stage(2);','host_stage(1);')
        # Preserve every diagnostic write and time it separately.
        log=r'fprintf(stderr, "  [GPU] %u triangles rasterised\n", s_gpu.tris_drawn);'
        kernel=once(kernel,log,'{ host_stage(2); '+log+' host_stage(3); }')
        gpu=(out/'host_gpu.hpp').read_text()
        gpu=once(gpu,'if (j==resources.textures.size())','if (j==resources.textures.size()) { unsigned prior=host_stage(6);')
        gpu=once(gpu,'RESOURCE_STATE_PIXEL_SHADER_RESOURCE,spec.mip_count);','RESOURCE_STATE_PIXEL_SHADER_RESOURCE,spec.mip_count); host_stage(prior); }')
        (out/'host_gpu.hpp').write_text(gpu)
        depth=once((here/'depth_mask.hpp').read_text(),'static DepthMask gpu(ctx);','unsigned prior=host_stage(8); static DepthMask gpu(ctx); host_stage(prior);')
        (out/'pace_depth.hpp').write_text(depth)
        header=once((out/'host_forest.h').read_text(),'forest.sample<=48','forest.sample<=48 || forest.sample==180')
        (out/'host_forest.h').write_text(header)
        bridge=(out/'bridge.cpp').read_text()
        bridge=bridge.replace('"depth_mask.hpp"','"pace_depth.hpp"')
        for start,end in [('chained=std::make_unique','        auto desc='),
                          ('static ScreenReduce<true> flat','            return flat.run'),
                          ('static ScreenReduce<> reduce','            return reduce.run'),
                          ('static BatchResources screen','            if (batches<2'),
                          ('auto capacity = *state;', '        }\n#if TA_CHAIN >= 3')]:
            a=bridge.index(start)
            z=bridge.index(end,a)
            bridge=bridge[:a]+'unsigned prior=host_stage(9); '+bridge[a:z]+'host_stage(prior);\n'+bridge[z:]
        (out/'bridge.cpp').write_text(bridge)
    return kernel.replace('"forest.h"','"host_forest.h"')
