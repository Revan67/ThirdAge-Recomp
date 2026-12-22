"""Link a new diagnostic executable from the separate gameplay build's object list."""
from pathlib import Path
import subprocess
import re

here = Path(__file__).resolve().parent
root = here.parents[1]
base = root / "dump/analysis/shared-entry-party-trace"
build = base / "build"
src = base / "source/vendor/xboxrecomp/src"
out = root / "dump/analysis/d3d12-replay"
out.mkdir(exist_ok=True)
kernel = (src / "kernel/nv2a_pb_exec.c").read_text()
# Transform only the diagnostic copy. All these reads follow forest.h.
for option, expected in (("RECOMP_NV2A_BC1_FILTER",1), ("RECOMP_PB_EXEC_VERBOSE",3),
                         ("RECOMP_PB_DRAW_TRACE",1)):
    key = f'getenv("{option}")'
    if kernel.count(key)!=expected:
        raise RuntimeError(key)
    kernel=kernel.replace(key,f"FOREST_OPTION({option})")
for key, insert in [
    ("static void write_raster_fragment(", '#include "forest.h"\n'),
    ("    for (y = miny; y < maxy; y++) {",
     "    if (forest_triangle(a,b,c,uv,reciprocal_w,depth,colors,combine && filters[0].sampler.base!=NULL,argb)) return;\n"),
    ("    for (i = 0; ; i++) {\n        uint32_t t[3];", "    forest_begin(projective,zeta);\n"),
    ("    if (s_gpu.tris_drawn && (s_gpu.tris_drawn % 500) == 0)", "    forest_end(zeta);\n"),
    ("            xbox_FramebufferWindowPresent(dma_resolve(s_gpu.drawn_offset),",
     "            forest_flip(dma_resolve(s_gpu.drawn_offset),s_gpu.drawn_pitch);\n"),
]:
    if kernel.count(key)!=1:
        raise RuntimeError(key)
    kernel = kernel.replace(key,insert+key)
# Reuse the software rasterizer on two private copies after the selected draw.
# One mirrors the live software frame to detect unobserved writers at flip.
start = kernel.index("static void raster_triangle(",kernel.index('#include "forest.h"'))
brace = kernel.index("{",start)
signature = kernel[start:brace]
kernel = kernel[:start]+kernel[start:].replace("static void raster_triangle(", "static void forest_raster(",1)
kernel = kernel.replace("static uint8_t *s_surface;", "static uint8_t *forest_override;\nstatic uint8_t *s_surface;")
kernel = kernel.replace("s_surface = (uint8_t *)mem + base;", "s_surface = forest_override ? forest_override : (uint8_t *)mem + base;")
end = kernel.index("\n}",start)+2
wrapper = """
{
    forest_before_triangle();
    forest_raster(a,b,c,argb,uv,reciprocal_w,depth,zeta,colors);
    if (surface_bpp()!=4 && surface_bpp()!=2) return; /* Same early exit as forest_raster. */
    if (forest.paired && screen.small && dma_resolve(s_gpu.color_offset)==screen.small) {
        if (s_gpu.pitch!=1024 || surface_bpp()!=4 || s_gpu.clip_x+s_gpu.clip_w>256 ||
            s_gpu.clip_y+s_gpu.clip_h>256 || zeta) forest_fail("unsupported intermediate");
        uint8_t *saved=s_surface;
        int collecting=forest.collecting;
        forest.collecting=0;
        for (int i=0;i<(collecting ? 1 : 2);++i) {
            forest_override=(uint8_t*)screen.scratch[i];
            forest_raster(a,b,c,argb,uv,reciprocal_w,depth,NULL,colors);
        }
        if (collecting && screen.mode==3) {
            forest_override=(uint8_t*)screen.hybridControl;
            reduction_source=(const uint8_t*)screen.source;
            forest_raster(a,b,c,argb,uv,reciprocal_w,depth,NULL,colors);
            reduction_source=NULL;
        }
        forest.collecting=collecting;
        forest_override=NULL;
        s_surface=saved;
        return;
    }
    if (!forest.paired || !forest.active ||
        dma_resolve(s_gpu.color_offset)!=forest.offset) return;
    if (s_gpu.pitch!=2560 || surface_bpp()!=4 || s_gpu.clip_x+s_gpu.clip_w>640 ||
        s_gpu.clip_y+s_gpu.clip_h>480 || (zeta && (zeta!=forest.zeta || s_gpu.zeta_pitch!=2560)))
    {
        fprintf(stderr,"[forest] pitch=%u bpp=%u clip=%u,%u z=%p expected=%p zp=%u\\n",
                s_gpu.pitch,surface_bpp(),s_gpu.clip_x+s_gpu.clip_w,s_gpu.clip_y+s_gpu.clip_h,
                zeta,forest.zeta,s_gpu.zeta_pitch);
        forest_fail("unsupported later surface");
    }
    uint8_t *saved=s_surface;
    int collecting=forest.collecting;
    forest.collecting=0;
#ifdef TA_BLEND_GPU
    if (collecting && screen.mode==6) {
        forest_override=(uint8_t*)screen.flatControl;
        forest_raster(a,b,c,argb,uv,reciprocal_w,depth,NULL,colors);
    }
#endif
    for (int i=0;i<(collecting ? 1 : 2);++i) {
        forest_override=(uint8_t*)forest.shadow[i][0];
#ifdef TA_DEPTH_MASK
        unsigned before=depth_calls[0]+depth_calls[1];
#endif
        forest_raster(a,b,c,argb,uv,reciprocal_w,depth,
                      zeta ? (uint8_t*)forest.shadow[i][1] : NULL,colors);
#ifdef TA_DEPTH_MASK
        if (i==0 && before!=depth_calls[0]+depth_calls[1]) {
            for (unsigned row=0;row<464;row++) {
                if (memcmp(zeta+row*2560,forest.shadow[0][1]+640*row,608*4)) forest_fail("early Z depth mismatch");
                if (memcmp(saved+row*2560,forest.shadow[0][0]+640*row,608*4)) forest_fail("early Z color mismatch");
            }
            ++depth_checks;
        }
#endif
    }
    forest.collecting=collecting;
    forest_override=NULL;
    s_surface=saved;
}
"""
kernel = kernel[:end]+"\n"+signature+wrapper+kernel[end:]
# Mirror in-place sampling of the small target on private copies.
kernel=kernel.replace("static uint8_t *forest_override;", "")
kernel=kernel.replace("static int sample_texture_stage(", "static const uint8_t *reduction_source;\nstatic uint8_t *forest_override;\nstatic int sample_texture_stage(")
kernel=kernel.replace("p = mem + tex->offset + (size_t)v * tex->pitch;",
    """p = (reduction_source ? reduction_source : forest_override && tex->color==0x1e && tex->width==256 && tex->height==256 &&
          tex->pitch==1024 && s_gpu.pitch==1024 && tex->offset==dma_resolve(s_gpu.color_offset)
          ? forest_override : mem+tex->offset) + (size_t)v * tex->pitch;""")
kernel=kernel.replace("static void clear_surface(uint32_t param)", "static void forest_clear_depth(uint8_t*,unsigned,unsigned,unsigned,unsigned,unsigned);\nstatic void clear_surface(uint32_t param)")
kernel=kernel.replace("++s_gpu.zeta_clears;", "++s_gpu.zeta_clears; forest_clear_depth(zeta,x0,x1,y0,y1,mask);")
for key in ("clear_surface(param);","s_gpu.color_offset = param;", "s_gpu.pitch = param & 0xFFFF;", "s_gpu.zeta_offset = param;", "s_gpu.format = param;", "s_gpu.zeta_handle = param;", "case NV097_FLIP_STALL:"):
    if kernel.count(key)!=1:
        raise RuntimeError(key)
    kernel=kernel.replace(key,key+" forest_flush();" if key.startswith("case") else "forest_flush(); "+key)
import sys
residency=next((i for i in (1,2,3) if f"--chain{i}" in sys.argv),0)
control="--barriers" in sys.argv
if residency or control:
    if "--profile" in sys.argv: raise ValueError("Use the separate transfer baseline for profiling")
    sys.argv.append("--blends")
    # Raster setup may fetch vertices before forest_begin checks texture aliases.
    key="static void raster_batch(void)\n{"
    assert kernel.count(key)==1
    kernel=kernel.replace(key,key+"\n    forest_vertex_barrier();")
    for event in ("case NV097_WAIT_FOR_IDLE:","case 0x1D70: {"):
        if kernel.count(event)!=1: raise ValueError(event)
        kernel=kernel.replace(event,event+" if(forest.batches) ++forest.barriers; forest_flush();")
bridge=here/"bridge.cpp"
pace="--pace" in sys.argv
host=pace or "--host" in sys.argv
if host and (residency!=3 or control or "--profile" in sys.argv):
    raise ValueError("Use --host with --chain3 alone")
if "--profile" in sys.argv:
    from stage_profile import instrument
    kernel=instrument(kernel,here,out,lean="--lean" in sys.argv,stalls="--stalls" in sys.argv,buffered="--buffered" in sys.argv,
                      transfers="--blends" in sys.argv,audit="--audit" in sys.argv)
    bridge=out/"bridge.cpp"
kernel=kernel.replace('#include "nv2a_projective_clip.h"', '#include "nv2a_projective_clip.h"\n#include "forest_clip.h"')
call="nv2a_clip_triangle(vertices, bounds, clipped)"
assert kernel.count(call)==1
kernel=kernel.replace(call,"forest_clip(vertices, bounds, clipped)")
if "--verify" in sys.argv:
    kernel=kernel.replace("unsigned count = forest_clip(vertices, bounds, clipped);", """unsigned count = forest_clip(vertices, bounds, clipped);
    Nv2aClipVertex reference[NV2A_CLIPPED_TRIANGLE_MAX];
    unsigned original=nv2a_clip_triangle(vertices,bounds,reference);
    if (count!=original || memcmp(clipped,reference,count*sizeof(*reference))) forest_fail("clip mismatch");""")
if "--blends" in sys.argv:
    kernel="#define TA_BLEND_GPU 1\n"+kernel
if "--depth" in sys.argv or "--blends" in sys.argv:
    if "--profile" in sys.argv and "--blends" not in sys.argv: raise ValueError("Depth dispatch not instrumented")
    key="    for (y = miny; y < maxy; y++) {"
    assert kernel.count(key)==1
    kernel="#define TA_DEPTH_MASK 1\n"+kernel.replace(key,
        "    int early=forest_depth_test(a,b,c,depth,area,zeta);\n"+key)
    key="            float px = (float)x + 0.5f, py = (float)y + 0.5f;"
    assert kernel.count(key)==1
    kernel=kernel.replace(key,'''            if (early && !(depth_bits[y][x>>5] & (1u<<(x&31)))) {
                if (!depth_bits[y][x>>5]) x|=31;
                continue;
            }
'''+key)
if host:
    from host_profile import instrument
    kernel=instrument(src,here,out,kernel,"--detail" in sys.argv)
    bridge=out/"bridge.cpp"
clock_run="--clock-run" in sys.argv
tutorial=clock_run or "--tutorial" in sys.argv
steady=tutorial or "--steady" in sys.argv
indexed=steady or "--indexed" in sys.argv
if indexed:
    if residency!=3 or control or host or "--verify" in sys.argv:
        raise ValueError("Use --chain3 --indexed")
    scan=(src/"kernel/nv2a_pb_scan.c").read_text()
    marker="static void stream_method("
    call="    note(subch, method);"
    header=(here/"forest.h").read_text()
    if scan.count(marker)!=1 or scan.count(call)!=1 or header.count("++forest.sample;")!=1:
        raise RuntimeError("Inventory instrumentation site changed")
    scan=scan.replace(marker,'#include "indexed_note.h"\n'+marker).replace(call,"    pb_fast(subch, method);")
    scan+=r'''
void indexed_report(unsigned frame) {
    static uint64_t previous;
    uint64_t n=0;
    for(int i=0;i<s_seen_count;i++) {
        unsigned s=s_seen[i].subch,m=s_seen[i].method;
        if(pb_valid(s,m) && pb_slot[s][m/4]!=i+1) abort();
        n+=s_seen[i].count;
    }
    fprintf(stderr,"[inventory] frame=%u distinct=%d methods=%llu\n",frame,s_seen_count,(unsigned long long)(n-previous));
    previous=n;
}
'''
    if steady:
        from stage_profile import once
        scan=once(scan,'uint32_t nv2a_pb_consume(', 'extern void forest_scan(int);\nuint32_t nv2a_pb_consume(')
        scan=once(scan,'    uint32_t consumed = nv2a_push_run','    forest_scan(1);\n    uint32_t consumed = nv2a_push_run')
        scan=once(scan,'    return consumed;', '    forest_scan(0); return consumed;')
        header=header.replace('if (forest.sample==1) fprintf','if (forest.paired && forest.sample==1) fprintf')
    (out/"indexed_scan.c").write_text('#include <stdlib.h>\n'+scan)
    if steady:
        from stage_profile import once
        kernel=once(kernel,'if (s_gpu.tris_drawn && (s_gpu.tris_drawn % 500) == 0)',
            'static unsigned last_report; if (s_gpu.tris_drawn && s_gpu.tris_drawn!=last_report && (s_gpu.tris_drawn % 500) == 0 && (last_report=s_gpu.tris_drawn))')
        kernel=once(kernel,'if ((s_gpu.draws % 200) == 0)','if ((s_gpu.draws % 10000) == 0)')
        # The launcher only needs screenshots up to New Game. Stop writing
        # transition BMPs without changing the window blit or guest events.
        video=(src/"video/fb_present.c").read_text()
        start=video.index('        static unsigned burst_frames;')
        end=video.index('        /* Four-second cadence',start)
        video=video[:start]+'''        if (InterlockedCompareExchange(&thirdage_transition_capture,1,1)) series=NULL;
'''+video[end:]
        if clock_run:
            header=once(header,"static void forest_fail(", '#include "battle_profile.h"\nstatic void forest_fail(')
            header=once(header,'++forest.flips;', '++forest.flips; observe_flip();')
            header=once(header,'    if (!forest.batches) { screen.mode=0; return; }','    if (!forest.batches) { screen.mode=0; return; } ++observation.groups;')
            kernel=once(kernel,'    int early=forest_depth_test', '''    LARGE_INTEGER begin_sw,end_sw;
    unsigned bin=(s_gpu.sample_mask ? texture_stage(0)->color&31u : 0u)
        | (s_gpu.blend_enable?32u:0) | (depth?64u:0) | (combine?128u:0);
    if ((bin==0xee || bin==0xcc || bin==0xec || bin==0xcf) && forest.flips%20==0) {
        static unsigned last_seq, count;
        static uint32_t keys[128];
        if(last_seq!=forest.flips){last_seq=forest.flips; count=0;}
        const Texture *bt=texture_stage(0);
        unsigned key=bt->format_word ^ bt->offset ^ s_gpu.idx_count;
        unsigned j=0; while(j<count && keys[j]!=key) ++j;
        if(j==count && count<128){
            keys[count++]=key;
            fprintf(stderr,"[mat] %u %x idx=%u fmt=%x filter=%x size=%ux%u addr=%u,%u z=%x/%u a=%u/%x/%u blend=%x/%x/%x mask=%x double=%d clip=%d,%d,%d,%d ready=%d clamp=%d\\n",
                forest.flips,bin,s_gpu.idx_count,bt->format_word,bt->filter,bt->width,bt->height,bt->addr_u,bt->addr_v,s_gpu.depth_func,s_gpu.depth_write,s_gpu.alpha_enabled,s_gpu.alpha_func,s_gpu.alpha_ref,s_gpu.blend_sfactor,s_gpu.blend_dfactor,s_gpu.blend_equation,s_gpu.sample_mask,nv2a_rc_is_double_modulate(&s_gpu.combiner),s_gpu.clip_x,s_gpu.clip_y,s_gpu.clip_w,s_gpu.clip_h,forest.ready,s_gpu.depth_clamp);
        }
    }
    QueryPerformanceCounter(&begin_sw);
    int early=forest_depth_test''')
            kernel=once(kernel,'    s_gpu.tris_drawn++;','''    QueryPerformanceCounter(&end_sw);
    observation.sw[bin].ticks+=end_sw.QuadPart-begin_sw.QuadPart;
    observation.sw[bin].tris++;
    observation.sw[bin].large+=(maxx-minx)*(maxy-miny)>=100000;
    s_gpu.tris_drawn++;''')
        if tutorial:
            # Check a whole triangle before appending any of its vertices.
            # Drain the completed prefix, then let the normal rasterizer
            # handle this triangle and the remainder of its original batch.
            header=once(header,'static int forest_triangle(', 'static void forest_end(uint8_t *);\nstatic int forest_triangle(')
            header=once(header,'    const float *xy[]={a,b,c};',r'''    if(!screen.mode && !forest.paired) {
        for(int k=0;k<3;++k) {
            if (!isfinite(z[k]) || forest_invalid_z(z[k]) || !(w[k]>0) || !isfinite(w[k])) {
                static unsigned rejected;
                if (++rejected<=4)
                    fprintf(stderr,"[tutorial-depth] flip=%u z=%g w=%g prefix=%u\n",
                        forest.flips,z[k],w[k],forest.draw.vertex_count-forest.first);
                forest_end(forest.zeta);
                forest_flush();
                return 0;
            }
        }
    }
    const float *xy[]={a,b,c};''')
            video=once(video,'        if (InterlockedCompareExchange(&thirdage_transition_capture,1,1)) series=NULL;','')
            video=once(video,'captures < 150','captures < 1100')
            video=once(video,'GetTickCount64() + 4000','GetTickCount64() + 2000')
            video=once(video,'    s_fb_latched = 1;',r'''    s_fb_latched = 1;
    static unsigned seq;
    static LARGE_INTEGER freq;
    static FILE *timing;
    if (!seq) {
        QueryPerformanceFrequency(&freq);
        char file[1024];
        snprintf(file,sizeof(file),"%s/presents.bin",getenv("TA_FOREST_DIR"));
        timing=fopen(file,"wb");
        if(!timing) abort();
        fwrite(&freq,sizeof(freq),1,timing);
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    fwrite(&now,sizeof(now),1,timing);
    if(!(++seq%16)) fflush(timing);''')
            video=once(video,'                ++captures;',r'''            {
                LARGE_INTEGER stamp;
                QueryPerformanceCounter(&stamp);
                fprintf(stderr,"[shot] %u %lld\n",captures,stamp.QuadPart);
                ++captures;
            }''')
            header=once(header,'++forest.flips;',r'''++forest.flips;
    if(!(forest.flips%60)) fprintf(stderr,"[tutorial] flip=%u sample=%u draws=%u\n",forest.flips,forest.sample,forest.draws);''')
        (out/"steady_video.c").write_text(video)
        kernel=once(kernel,'void nv2a_pb_exec_report(void)\n{','void nv2a_pb_exec_report(void)\n{\n    if (forest.sample && forest.sample<180) return;')
        import steady_vp
        if "--survey" in sys.argv:
            kernel=steady_vp.survey(kernel)
        elif "--vp" in sys.argv:
            kernel=steady_vp.generate(src,out,kernel,Path(sys.argv[sys.argv.index("--vp")+1]))
        kernel=once(kernel,'    forest_begin(projective,zeta);','    mask_source[0]=mask_source[1]=NULL; forest_begin(projective,zeta);')
        header=once(header,'++forest.sample;',r'''++forest.sample;
    if(forest.sample==180 || (forest.paired && forest.sample==48))
        fprintf(stderr,"[mask] reused=%u\n",reused_masks);''')
        header=once(header,'if (!forest.paired) forest_transfer(zeta,0);',
            'if (!forest.paired) { if (forest.pitch!=2560 || s_gpu.zeta_pitch!=2560) forest_fail("direct pitch"); }')
        header=once(header,'forest_transfer(zeta,1);','/* Direct readback already published both planes. */')
        header=once(header,'forest.planes[0],forest.planes[1],forest.materials,forest.slots,forest.batches,',
            '''forest.paired ? forest.planes[0] : (uint32_t*)((uint8_t*)xbox_GetMemoryOffset()+forest.offset),
            forest.paired ? forest.planes[1] : (uint32_t*)zeta,forest.materials,forest.slots,forest.batches,''')
        header='extern int forest_warm(void);\nextern void forest_pacing(unsigned,unsigned);\n'+header
        header=once(header,'++forest.flips;', '''++forest.flips;
    if (forest.flips==1 && forestOptions.TA_D3D12) {
        clock_t start=clock();
        if (!forest_warm()) forest_fail("GPU warmup");
        fprintf(stderr,"[warm] ms=%lld\\n",(long long)(clock()-start));
    }''')
        header=once(header,'++forest.sample;', '++forest.sample; forest_pacing(forest.sample,forest.flips);')
        header=once(header,'if (forest.sample<=48)', 'if (forest.paired ? forest.sample<=48 : forest.sample==180)')
        header='\n'.join(('    if (forest.paired) '+s.strip()) if s.startswith('    fprintf(stderr,') and 'fault=' not in s else s for s in header.splitlines())
    if tutorial:
        header=header.replace('forest_pacing(forest.sample,forest.flips);','')
        header=header.replace('forest.paired ? forest.sample<=48 : forest.sample==180','0')
    if clock_run and ("--battle" in sys.argv or "--battle-speed" in sys.argv):
        if "--battle-speed" in sys.argv:
            kernel="#define TA_BATTLE_SPEED 1\n"+kernel
            kernel=once(kernel,'if ((bin==0xee ||', 'if (0 && (bin==0xee ||')
            header=once(header,'forest.flips%97==0', '0')
            header=once(header,'!forest.paired && forest.flips%97 ?', '!forest.paired ?')
        kernel="#define TA_BATTLE 1\n"+kernel
        header=once(header,"forest.paired ? forest.planes[0] :", "battle_check ? battle_copy[0] : forest.paired ? forest.planes[0] :")
        header=once(header,"forest.paired ? forest.planes[1] :", "battle_check ? battle_copy[1] : forest.paired ? forest.planes[1] :")
    (out/"indexed_forest.h").write_text('extern void indexed_report(unsigned);\n'+header.replace("++forest.sample;","++forest.sample; indexed_report(forest.sample);" if not steady else "++forest.sample;"))
    kernel=kernel.replace('"forest.h"','"indexed_forest.h"')
(out/"forest.c").write_text(kernel)
log = build/"third_age_recomp.dir/Release/third_age_recomp.tlog/link.command.1.tlog"
args = log.read_text(encoding="utf-16").splitlines()[1:]
for flag, ext in [("OUT","exe"),("PDB","pdb"),("IMPLIB","lib")]:
    args[0], n = re.subn('/'+flag+':"[^"]+"',lambda _: f'/{flag}:"{out}/forest.{ext}"',args[0])
    if n!=1:
        raise RuntimeError(flag)
args.extend([f'"{out}/forest.obj"',f'"{out}/bridge.obj"',"d3d12.lib"])
if host:
    args.extend(f'"{out}/host_{name}.obj"' for name in ("scan","mem","time"))
if steady: args.append(f'"{out}/steady_video.obj"')
if indexed: args.append(f'"{out}/indexed_scan.obj"')
(out/"forest.rsp").write_text("\n".join(args))
dev = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat")
common = f'/c /nologo /O2 /MD /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"{here}" /I"{src}/nv2a"'
if steady: common+=" /DTA_STEADY=1 /Ob3"
common += f" /DTA_CHAIN={residency if not control else -1}"
cmd = f'call "{dev}" -arch=x64 -no_logo && cl {common} /std:c11 /I"{src}" /I"{src}/kernel" /D_CRT_SECURE_NO_WARNINGS forest.c'
if steady: cmd+=f' /I"{src}/video" steady_video.c'
if indexed: cmd+=" indexed_scan.c"
if host: cmd+=" host_scan.c host_mem.c host_time.c"
cmd += f' && cl {common} /std:c++17 /EHsc /I. "{bridge}"'
cmd += f' && cd /d "{build}" && link @"{out}/forest.rsp"'
subprocess.run(cmd,cwd=out,shell=True,check=True)

import shutil
binary="forest_clock.exe" if clock_run else "forest_tutorial.exe" if tutorial else "forest_steady.exe" if steady else "forest_pace.exe" if pace else "forest_indexed.exe" if indexed else "forest_host.exe" if host else "forest_barriers.exe" if control else f"forest_chain{residency}.exe" if residency else "forest_profile.exe" if "--profile" in sys.argv else "forest_blends.exe" if "--blends" in sys.argv else "forest_depth.exe" if "--depth" in sys.argv else "forest_resident.exe"
shutil.copy2(out/"forest.exe",build/"Release"/binary)
