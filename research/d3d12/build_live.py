"""Prepare the CMake renderer sources or link a separate diagnostic replay."""
from pathlib import Path
import subprocess
import re
import sys

here = Path(__file__).resolve().parent
root = here.parents[1]
base = root / "dump/analysis/shared-entry-party-trace"
build = base / "build"
src = base / "source/vendor/xboxrecomp/src"
out = root / "dump/analysis/d3d12-replay"
candidate = sys.argv[1:] == ["--standard", "--combat-candidate"]
standard = candidate or sys.argv[1:] == ["--standard"]
if not standard and ("--combat-candidate" in sys.argv or "--standard" in sys.argv):
    raise SystemExit("Use --standard with only the optional --combat-candidate flag")
if standard:
    work = root / "build" / ("combat-candidate" if candidate else "repro")
    src = work / "xbox/src"
    out = work / "gpu"
    sys.argv.extend(["--chain3", "--tutorial", "--battle-speed"])
out.mkdir(exist_ok=True)
def emit(name, data):
    path = out / name
    if not standard or not path.exists() or path.read_text() != data:
        path.write_text(data)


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
    if "--async-release" in sys.argv:
        scan=once(scan,"    *word = *(const volatile", """    extern void forest_stream_guard(uintptr_t);
    forest_stream_guard((uintptr_t)xbox_GetMemoryOffset()+XBOX_CONTIG_BASE+physical);
    *word = *(const volatile""")
        scan=once(scan,"    forest_scan(0); return consumed;", "    extern void forest_end_scan(void); forest_end_scan(); forest_scan(0); return consumed;")
    emit("indexed_scan.c", '#include <stdlib.h>\n'+scan)
    if steady:
        kernel=once(kernel,'if (s_gpu.tris_drawn && (s_gpu.tris_drawn % 500) == 0)',
            'static unsigned last_report; if (s_gpu.tris_drawn && s_gpu.tris_drawn!=last_report && (s_gpu.tris_drawn % 500) == 0 && (last_report=s_gpu.tris_drawn))')
        kernel=once(kernel,'if ((s_gpu.draws % 200) == 0)','if ((s_gpu.draws % 10000) == 0)')
        if "--quiet-clock" in sys.argv:
            if not clock_run: raise ValueError("Requires frame timing")
            kernel=once(kernel,"if ((s_gpu.draws % 10000) == 0)", "if ((s_gpu.draws % 1000000) == 0)")
        # The launcher only needs screenshots up to New Game. Stop writing
        # transition BMPs without changing the window blit or guest events.
        if not standard:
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
        if tutorial and not standard:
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
        if not standard:
            (out/"steady_video.c").write_text(video)
        kernel=once(kernel,'void nv2a_pb_exec_report(void)\n{','void nv2a_pb_exec_report(void)\n{\n    if (forest.sample && forest.sample<180) return;')
        if "--survey" in sys.argv:
            import steady_vp
            kernel=steady_vp.survey(kernel)
        elif "--vp" in sys.argv:
            import steady_vp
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
    if (standard or clock_run) and ("--battle" in sys.argv or "--battle-speed" in sys.argv):
        if "--battle-speed" in sys.argv:
            kernel="#define TA_BATTLE_SPEED 1\n"+kernel
            if standard:
                pass  # No timing overlay in the standard renderer.
            elif "--blend-trace" in sys.argv:
                kernel=once(kernel,'        unsigned key=bt->format_word', """        if(bin==0xeb && forest.flips%64==0) {
            static unsigned lastPalette;
            if(lastPalette!=forest.flips){
                lastPalette=forest.flips;
                fprintf(stderr,"[pal] %u set=%x word=%x off=%x sw=%d uv=%g,%g mode=%u idx=%u\\n",forest.flips,s_tex_set[8],s_tex_reg[8],dma_resolve(s_tex_reg[8]&~63u),tex_size_from_format(bt->color),uv[0][0][0],uv[0][0][1],s_gpu.prim,s_gpu.idx_count);
            }
        }
        unsigned key=bt->format_word""")
                kernel=once(kernel,'if ((bin==0xee || bin==0xcc || bin==0xec || bin==0xcf) && forest.flips%20==0)', 'if ((bin==0xeb || bin==0xec) && forest.flips%8==0)')
                kernel=once(kernel,'            keys[count++]=key;', '''            keys[count++]=key;
            fprintf(stderr,"[blend-state] %u %x offset=%x pitch=%u ctrl=%x rc=%x/%x rgb=%x/%x a=%x/%x final=%x/%x color=%x z=%p flags=%d/%d/%d\\n",forest.flips,bin,bt->offset,bt->pitch,bt->control,s_gpu.combiner.control,s_gpu.combiner.shader,s_gpu.combiner.rgb_in[0],s_gpu.combiner.rgb_out[0],s_gpu.combiner.alpha_in[0],s_gpu.combiner.alpha_out[0],s_gpu.combiner.final[0],s_gpu.combiner.final[1],s_gpu.color_write_disabled,zeta,!!colors,!!reciprocal_w,!!filters[0].sampler.base);''')
            elif "--trace-ee" in sys.argv:
                kernel=once(kernel,'if ((bin==0xee || bin==0xcc || bin==0xec || bin==0xcf) && forest.flips%20==0)', 'if (bin==0xee && forest.flips%8==0)')
            else:
                kernel=once(kernel,'if ((bin==0xee ||', 'if (0 && (bin==0xee ||')
            header=once(header,'extra==3 || forest.flips%97==0', 'extra==3 || 0')
            header=once(header,'!forest.paired && forest.flips%97 ?', '!forest.paired ?')
        kernel="#define TA_BATTLE 1\n"+kernel
        header=once(header,"forest.paired ? forest.planes[0] :", "battle_check ? battle_copy[0] : forest.paired ? forest.planes[0] :")
        header=once(header,"forest.paired ? forest.planes[1] :", "battle_check ? battle_copy[1] : forest.paired ? forest.planes[1] :")
    if "--live-vp" in sys.argv:
        if not (clock_run and "--battle-speed" in sys.argv and ("--narrow-batches" in sys.argv or "--compact-fixed" in sys.argv) and "--vp" in sys.argv):
            raise ValueError("Live VP requires clock, narrow battle-speed and VP input")
        if any(x in sys.argv for x in ("--geometry","--fixed-cache","--check-fixed","--shader-capture")):
            raise ValueError("Separate live VP diagnostic required")
        from live_vp import generate
        kernel=generate(here,out,Path(sys.argv[sys.argv.index("--vp")+1]),kernel,
                        "--compact-fixed" in sys.argv and "--compare-fixed-gpu" in sys.argv)
    if "--shader-capture" in sys.argv:
        kernel=once(kernel,"    if(forest.sample) ++vp_calls;",r"""
    static unsigned sampled, calls;
    if(forest.sample && sampled<4096 && !(calls++%8192)) {
        static FILE *capture;
        if(!capture) {
            char path[1024];
            snprintf(path,sizeof(path),"%s/vertex-inputs.bin",forestOptions.TA_FOREST_DIR);
            capture=fopen(path,"wb");
        }
        const Nv2aVertexProgram *vp=&s_gpu.vertex_program;
        unsigned start=vp->start,n=0;
        while(start<136 && n<136-start && vp->valid[start+n]==15) {
            if(vp->code[start+n++][3]&1) break;
        }
        if(!capture || !n || !(vp->code[start+n-1][3]&1)) forest_fail("capture shader");
        if(!fwrite(&n,4,1,capture) || fwrite(vp->code+start,16,n,capture)!=n ||
           !fwrite(inputs,sizeof(inputs),1,capture) ||
           !fwrite(vp->constants,sizeof(vp->constants),1,capture)) forest_fail("write shader sample");
        if(!(++sampled%64)) fflush(capture);
    }
    if(forest.sample) ++vp_calls;""")
    if standard or "--fixed-cache" in sys.argv or "--check-fixed" in sys.argv:
        if not (standard or clock_run) or "--geometry" in sys.argv:
            raise ValueError("Fixed cache requires a separate clock run")
        if "--check-fixed" in sys.argv:
            kernel="#define TA_CHECK_FIXED 1\n"+kernel
        if not standard:
            kernel="#define TA_DRAW_VERTEX_CACHE 1\n"+kernel
        kernel=once(kernel,"static void raster_projective(",
                    '#ifdef TA_DRAW_VERTEX_CACHE\n#include "fixed_cache.h"\n#endif\nstatic void raster_projective(')
        kernel=once(kernel,"    raster_clipped(vertices, argb, smooth, uv != NULL, zeta);",
            """#if defined(TA_DRAW_VERTEX_CACHE) && defined(TA_CHECK_FIXED)
    fixed_check_original(vertices, smooth, uv!=NULL);
#endif
    raster_clipped(vertices, argb, smooth, uv != NULL, zeta);""")
        kernel=once(kernel,"    int textured;\n\n    if (!projective",
            """#ifdef TA_DRAW_VERTEX_CACHE
    if (fixed_enabled && fixed_triangle(i0,i1,i2,argb,zeta)) return;
#endif
    int textured;

    if (!projective""")
        kernel=once(kernel,"forest_begin(projective,zeta);","forest_begin(projective,zeta);\n#ifdef TA_DRAW_VERTEX_CACHE\n    fixed_begin(projective,zeta);\n#endif")
        kernel=once(kernel,"    forest_end(zeta);","#ifdef TA_DRAW_VERTEX_CACHE\n    fixed_end();\n#endif\n    forest_end(zeta);")
        if standard:
            kernel=once(kernel,'#include "fixed_cache.h"', """#include "fixed_cache.h"
#ifdef TA_COMBAT_STRIPS
#include "short_strips.h"
#endif""")
            kernel=once(kernel,"    for (i = 0; ; i++) {", """#ifdef TA_COMBAT_STRIPS
    i = collect_fixed_strip(zeta);
#else
    i = 0;
#endif
    for (; ; i++) {""")
    joint="--joint-profile" in sys.argv
    if joint and ("--live-vp" not in sys.argv or "--profile-rcp" in sys.argv or "--check-vp" in sys.argv):
        raise ValueError("Joint profile requires timing-mode live VP")
    transition="--transition-profile" in sys.argv
    if transition and ("--fast-clip" not in sys.argv or "--verify-async" in sys.argv):
        raise ValueError("Profile fast clip without replay")
    pace_cost="--pace-cost" in sys.argv
    if pace_cost and ("--sync-runs" not in sys.argv or transition or joint):
        raise ValueError("Pace profiling requires standalone sync runs")
    if joint or transition or pace_cost or "--geometry" in sys.argv:
        if not joint and not transition and not pace_cost and not (clock_run and "--battle-speed" in sys.argv and "--trace-gaps" in sys.argv):
            raise ValueError("Geometry timing requires --clock-run --battle-speed --trace-gaps")
        header=once(header,'#include "battle_profile.h"', '#include "geometry_profile.h"\n#include "battle_profile.h"')
        header=once(header,"static void forest_flush(void) {", """
static void geometry_flush_body(void);
static void forest_flush(void) {
    if (!forest.batches) { geometry_flush_body(); return; }
    unsigned prior=geometry_stage(GEO_FLUSH);
    geometry_flush_body();
    geometry_stage(prior);
}
static void geometry_flush_body(void) {""")
        kernel=once(kernel,"    raster_batch();","    geometry_stage(GEO_SETUP); raster_batch(); geometry_stage(GEO_OTHER);")
        kernel=once(kernel,"forest_begin(projective,zeta);",
            "if(!++geometry_epoch){memset(geometry_seen,0,sizeof(geometry_seen));++geometry_epoch;} geometry_stage(GEO_COLLECT); forest_begin(projective,zeta); geometry_stage(projective==2 ? GEO_PROGRAM : GEO_FIXED);")
        kernel=once(kernel,"    forest_end(zeta);","    geometry.tris+=i; geometry_stage(GEO_SETUP); forest_end(zeta);")
        kernel=once(kernel,"    int textured;\n\n    if (!projective", "    int textured;\n    if(projective==1) geometry_fixed(i0,i1,i2);\n\n    if (!projective")
        kernel=once(kernel,"unsigned count = forest_clip(vertices, bounds, clipped);",
            "unsigned count = forest_clip(vertices, bounds, clipped); ++clipCalls; clippedAway+=count<3;")
        kernel=once(kernel,"    ++s_program_projective_tris;", "    ++geometry.programTris; ++s_program_projective_tris;")
        kernel=once(kernel,"    if (!run_vertex_program(index, &output) || output.mask[0] != 15 ||",
            "    ++geometry.prepared; if (!run_vertex_program(index, &output) || output.mask[0] != 15 ||")
        header=once(header," observe_flip();", " geometry_report(forest.flips); observe_flip();")
        if pace_cost:
            kernel=once(kernel,"if(!live_collect(projective)) for", "i=0; if(!live_collect(projective)) for")
        if transition:
            kernel=once(kernel,"if(!live_collect(projective)) for", "i=0; if(!live_collect(projective)) for")
            header=once(header,"memcmp(data,forest.copies[slot],bytes)", "profile_material(data,forest.copies[slot],bytes)")
            header=once(header,'#include "geometry_profile.h"', '#include "geometry_profile.h"\n#include "transition_profile.h"')
            header=once(header,"geometry_report(forest.flips);","transition_report(forest.flips); geometry_report(forest.flips);")
        if joint:
            kernel=once(kernel,"if(!live_collect(projective)) for", "i=0; if(!live_collect(projective)) for")
            kernel=kernel.replace('forest_flush();','joint_flush("kernel",__LINE__);')
            header=once(header,"static void forest_flush(void);",
                "static void forest_flush(void);\nstatic void joint_flush(const char*,unsigned);")
            header=once(header,"forest.zeta!=zeta)) forest_flush();",
                """forest.zeta!=zeta)) joint_flush(
                    forest.batches>=(
#if defined(TA_BATTLE) && !defined(TA_NARROW_BATCHES)
                    !forest.paired && forest.draw.depth_write && forest.blend!=2 ? 2048 :
#endif
                    512) ? "capacity" :
                    forest.materials>=(!forest.paired ? (join?24:23) : (join?9:8)) ? "materials" :
                    forest.draw.vertex_count>(join?30000:25000) ? "vertices" : "state",__LINE__);""")
            header=header.replace('forest_flush();','joint_flush("collector",__LINE__);')
            header+='\n#include "joint_flush.h"\n'
    if "--coalesce" in sys.argv:
        if "--ay8" not in sys.argv or joint:
            raise ValueError("coalescing requires the AY8 speed path")
        # Vertex aliases are checked before forest_begin. Unsupported draws
        # still publish in forest_before_triangle before any software access.
        for guard in ("if (!projective || !zeta)", "!surface_begin_batch((uint8_t*)xbox_GetMemoryOffset()))"):
            header=once(header,guard+" { forest_flush(); return; }",
                        guard+" { if(forest.paired) forest_flush(); return; }")
    if "--coalesce" in sys.argv or standard:
        # Ignore only identical pure state setters. No release, wait,
        # clear or flip is elided. Pitch compares both packed fields.
        for field,value in (("format","s_gpu.format"),("pitch","(s_gpu.pitch | ((uint32_t)s_gpu.zeta_pitch<<16))"),
                            ("zeta_handle","s_gpu.zeta_handle"),("zeta_offset","s_gpu.zeta_offset"),
                            ("color_offset","s_gpu.color_offset")):
            key="forest_flush(); s_gpu."+field+" = param"
            guard="if("+value+"!=param) "
            if standard:
                guard="\n#ifdef TA_COMBAT_EFFECTS\n"+guard+"\n#endif\n"
            kernel=once(kernel,key,guard+key)
    if standard:
        header=once(header, "++forest.flips;", r"""++forest.flips;
    if (forest.enabled && forest.groups && !(forest.sample % 120))
        fprintf(stderr,"[D3D12] flip=%u draws=%u groups=%u\n",forest.flips,forest.draws,forest.groups);""")
        header=once(header,"if (!FOREST_OPTION(TA_FOREST_DIR)) return;",
                    "if (!FOREST_OPTION(TA_D3D12)) return;")
    emit("indexed_forest.h", 'extern void indexed_report(unsigned);\n'+header.replace("++forest.sample;","++forest.sample; indexed_report(forest.sample);" if not steady else "++forest.sample;"))
    kernel=kernel.replace('"forest.h"','"indexed_forest.h"')
if "--ay8" in sys.argv:
    if "--compact-fixed" not in sys.argv or "--release-trace" in sys.argv:
        raise ValueError("Use compact timing build")
    (out/'ay8_shader.inc').write_text('R"ay8('+ (here/'ay8.hlsl').read_text()+')ay8"')
    kernel=once(kernel,'#include "indexed_forest.h"','#include "indexed_forest.h"\n#include "ay8_pass.h"')
    kernel=once(kernel,'    QueryPerformanceCounter(&begin_sw);',r"""
#ifdef TA_VERIFY_AY8
    static uint32_t reference[640*480];
    uint32_t *gpu=reference;
#else
    uint32_t *gpu=(uint32_t*)s_surface;
#endif
    int ay8=bin==0x9b && bpp==4 && !colors && !reciprocal_w && !alpha_test &&
        !signed_projective && (maxx-minx)*(maxy-miny)>=100000 &&
        ay8_pass(a,b,c,area,uv,minx,miny,maxx,maxy,edge1|(edge2<<1)|(edge0<<2),gpu);
    if(ay8){
        static unsigned routed;
        if(++routed==1 || routed%128==0) fprintf(stderr,"[ay8] flip=%u triangles=%u\n",forest.flips,routed);
#ifndef TA_VERIFY_AY8
        return;
#endif
    }
    QueryPerformanceCounter(&begin_sw);""")
    kernel=once(kernel,'    observation.sw[bin].tris++;',r"""
#ifdef TA_VERIFY_AY8
    if(ay8){
        unsigned changed=0,peak=0;
        for(unsigned i=0;i<640*480;i++){
            uint32_t cpu=((uint32_t*)s_surface)[i];
            if(cpu==gpu[i]) continue;
            if(!changed) fprintf(stderr,"[ay8-first] %u,%u %08x %08x\n",i%640,i/640,cpu,gpu[i]);
            ++changed;
            for(unsigned j=0;j<32;j+=8){
                unsigned delta=abs((int)((cpu>>j)&255)-(int)((gpu[i]>>j)&255));
                if(delta>peak)peak=delta;
            }
        }
        fprintf(stderr,"[ay8-check] %u %u %u\n",forest.flips,changed,peak);
    }
#endif
    observation.sw[bin].tris++;""")
    kernel=once(kernel,'static void forest_raster(', '#include "release_overlap.h"\nstatic void forest_raster(')
    start=kernel.index('case 0x1D70: { if(forest.batches)')
    end=kernel.index('            static unsigned errors;',start)
    kernel=kernel[:start]+"""case 0x1D70: {
        uintptr_t memory=(uintptr_t)xbox_GetMemoryOffset();
        release_begin(semaphore_handle,semaphore_offset);
        if(forest.batches) ++forest.barriers;
        forest_flush();
        uint32_t instance,physical;
        if(!release_end(&instance,&physical)){
"""+kernel[end:]
if "--async-release" in sys.argv:
    kernel=once(kernel,'#include "release_overlap.h"', '#include "release_overlap.h"\n#include "async_release.h"')
    kernel=once(kernel,'    static uint32_t semaphore_handle, semaphore_offset;', '    before_method(subch,method);\n    static uint32_t semaphore_handle, semaphore_offset;')
    kernel=once(kernel,"        release_begin(semaphore_handle,semaphore_offset);", """        release_begin(semaphore_handle,semaphore_offset);
        forest_arm(forest.batches && !screen.mode && !forest.paired && !battle_check);""")
    kernel=once(kernel,"        if(!release_end(&instance,&physical)){", """        forest_arm(0);
        if(forest_pending()){
            if(deferred.pending || release_work.pending || !release_work.valid)
                forest_fail("invalid queued release");
            deferred.color=memory+forest.offset;
            deferred.depth=(uintptr_t)forest.zeta;
            deferred.word=memory+XBOX_CONTIG_BASE+release_work.physical;
            deferred.value=param;
            deferred.pending=1;
            return;
        }
        if(!release_end(&instance,&physical)){""")
if "--release-trace" in sys.argv:
    kernel=once(kernel,"case 0x1D70: { if(forest.batches)", "case 0x1D70: { unsigned pending=forest.batches; if(forest.batches)")
    kernel=once(kernel,'        if (getenv("RECOMP_SEMAPHORE_TRACE"))',r"""
        static unsigned nrelease;
        if(pending && nrelease++<200000)
            fprintf(stderr,"[rel] %u %u %x %x %x %x %x\n",forest.flips,pending,semaphore_handle,physical,param,forest.offset,s_gpu.zeta_offset);
        if (getenv("RECOMP_SEMAPHORE_TRACE"))""")
    kernel=once(kernel,'    QueryPerformanceCounter(&begin_sw);',r"""
    if(bin==0x9b && (maxx-minx)*(maxy-miny)>=100000){
        static unsigned last=~0u;
        if(last!=forest.flips || forest.flips%60==0){
            last=forest.flips;
            fprintf(stderr,"[rev] %u mask=%x rc=%x/%x xy=%g,%g %g,%g %g,%g flags=%d/%d/%d/%d bpp=%u pitch=%u dst=%x diffuse=%g,%g,%g,%g\n",last,s_gpu.sample_mask,s_gpu.combiner.control,s_gpu.combiner.shader,a[0],a[1],b[0],b[1],c[0],c[1],!!colors,!!reciprocal_w,alpha_test,signed_projective,bpp,s_gpu.pitch,dma_resolve(s_gpu.color_offset),diffuse[0],diffuse[1],diffuse[2],diffuse[3]);
            if(last%20==0){
                for(unsigned j=0;j<4;j++) if(s_gpu.sample_mask&(1<<j)){
                    const Texture *t=texture_stage(j);
                    fprintf(stderr,"[rev-t] %u fmt=%x off=%x %ux%u pitch=%u addr=%u,%u uv=%g,%g %g,%g %g,%g\n",j,t->color,t->offset,t->width,t->height,t->pitch,t->addr_u,t->addr_v,uv[j][0][0],uv[j][0][1],uv[j][1][0],uv[j][1][1],uv[j][2][0],uv[j][2][1]);
                }
                for(unsigned j=0;j<36;j++) fprintf(stderr,"%08x ",((unsigned*)&s_gpu.combiner)[j]);
                fprintf(stderr,"\n");
            }
        }
    }
    QueryPerformanceCounter(&begin_sw);""")
if "--strip-work" in sys.argv:
    if "--target-regions" not in sys.argv: raise ValueError("Requires target regions")
    kernel=once(kernel, """        for (i = 0; i < count && s_gpu.idx_count < NV_MAX_INDICES; i++)
            s_gpu.idx[s_gpu.idx_count++] = (uint16_t)(start + i);""", """        unsigned room=NV_MAX_INDICES-s_gpu.idx_count;
        if(count>room) count=room;
        uint16_t *dst=s_gpu.idx+s_gpu.idx_count;
        for(i=0;i+8<=count;i+=8){
            __m128i v=_mm_add_epi16(_mm_set1_epi16((short)(start+i)),_mm_setr_epi16(0,1,2,3,4,5,6,7));
            _mm_storeu_si128((__m128i*)(dst+i),v);
        }
        for(;i<count;i++) dst[i]=(uint16_t)(start+i);
#ifdef TA_VERIFY_ASYNC
        for(i=0;i<count;i++) if(dst[i]!=(uint16_t)(start+i)) forest_fail("draw array mismatch");
#endif
        s_gpu.idx_count+=count;""")
if "--texture-index" in sys.argv:
    if "--linear-strip" not in sys.argv: raise ValueError("Requires linear strips")
    kernel=once(kernel,"    for (i = 0; i < s_tex_use_count; i++) {",r"""
    // The statistics table only appends. Cache hits by full key and
    // remember misses only after the table has stopped growing.
    typedef struct { uint32_t offset,color; int result; } TexLookup;
    static TexLookup entries[256];
    TexLookup *e=entries+(((s_gpu.tex.offset>>7)^(s_gpu.tex.offset>>16)^s_gpu.tex.color)&255);
    if(e->result && e->offset==s_gpu.tex.offset && e->color==s_gpu.tex.color){
#ifdef TA_VERIFY_ASYNC
        int expected=-1;
        for(i=0;i<s_tex_use_count;i++)
            if(s_tex_use[i].offset==s_gpu.tex.offset && s_tex_use[i].color==s_gpu.tex.color){
                expected=i+1;
                break;
            }
        if(expected!=e->result || (expected<0 && s_tex_use_count!=PB_EXEC_MAX_TEXTURES))
            { fprintf(stderr,"texture statistics mismatch\n"); abort(); }
#endif
        if(e->result>0) ++s_tex_use[e->result-1].batches;
        return;
    }
    e->offset=s_gpu.tex.offset;
    e->color=s_gpu.tex.color;
    e->result=s_tex_use_count==PB_EXEC_MAX_TEXTURES ? -1 : s_tex_use_count+1;
    for (i = 0; i < s_tex_use_count; i++) {""")
    kernel=once(kernel,"            s_tex_use[i].batches++;","            e->result=i+1;\n            s_tex_use[i].batches++;")
if "--lean-draws" in sys.argv:
    kernel=once(kernel,'static void raster_batch(void)\n{', """static int rc_dirty=1;
static void raster_batch(void)
{""")
    kernel=once(kernel,'    s_gpu.combiner_ready=nv2a_rc_valid(&s_gpu.combiner);',"""    // Only rc_upload writes the combiner. Texture validity still varies per batch.
    if(rc_dirty){
        s_gpu.combiner_ready=nv2a_rc_valid(&s_gpu.combiner);
        rc_dirty=0;
    }
#ifdef TA_VERIFY_ASYNC
    if(s_gpu.combiner_ready!=nv2a_rc_valid(&s_gpu.combiner)) forest_fail("combiner cache");
#endif""")
    kernel=once(kernel,'if(subch==0 && nv2a_rc_upload(&s_gpu.combiner,method,param)) return;',
                'if(subch==0 && nv2a_rc_upload(&s_gpu.combiner,method,param)){rc_dirty=1;return;}')
if "--vertex-bounds" in sys.argv:
    kernel=once(kernel,"    int vertex_upload_handled = subch == 0", """    // before_method already processed dependencies. These three
    // methods do not write VP/RC state. Keep diagnostic traces intact.
    if(!subch && inited && !verbose_methods && !trace_vertex_shader &&
       (method==NV097_SET_BEGIN_END || method==NV097_DRAW_ARRAYS || method==NV097_ARRAY_ELEMENT16))
        goto primitive_dispatch;
    int vertex_upload_handled = subch == 0""")
    kernel=once(kernel,"    switch (method) {\n    case 0x01A4:", "primitive_dispatch:\n    switch (method) {\n    case 0x01A4:")
    kernel=once(kernel,"            s_gpu.attr[(method - NV097_SET_VERTEX_DATA_ARRAY_OFFSET) / 4].offset =", "            vertexBounds.valid=0;\n            s_gpu.attr[(method - NV097_SET_VERTEX_DATA_ARRAY_OFFSET) / 4].offset =")
    kernel=once(kernel,"            VertexAttr *a = &s_gpu.attr[(method - NV097_SET_VERTEX_DATA_ARRAY_FORMAT) / 4];", "            vertexBounds.valid=0;\n            VertexAttr *a = &s_gpu.attr[(method - NV097_SET_VERTEX_DATA_ARRAY_FORMAT) / 4];")
if "--target-watch" in sys.argv:
    kernel=once(kernel,"static void clear_surface(uint32_t param)", '#include "target_watch.h"\nstatic void clear_surface(uint32_t param)')
    kernel=once(kernel,"            ++s_gpu.zeta_clears;", "            if(s_gpu.zeta_pitch==2560) watch_write(zeta,1,mask);\n            ++s_gpu.zeta_clears;")
    kernel=once(kernel,"                    row[x] = (row[x] & ~mask) | (s_gpu.clear_zeta & mask);\n            }",
                "                    row[x] = (row[x] & ~mask) | (s_gpu.clear_zeta & mask);\n            }\n            if(s_gpu.zeta_pitch==2560) watch_write(zeta,2,s_gpu.clear_zeta);")
    kernel=once(kernel,'    for (y = y0; y <= y1; y++) {\n        uint8_t *row = mem + s_gpu.color_base', '    if(s_gpu.pitch==2560 && bpp==4) watch_write(mem+s_gpu.color_base,1,param);\n    for (y = y0; y <= y1; y++) {\n        uint8_t *row = mem + s_gpu.color_base')
    kernel=once(kernel,'    s_gpu.clears++;','    if(s_gpu.pitch==2560 && bpp==4) watch_write(mem+s_gpu.color_base,2,s_gpu.clear_color);\n    s_gpu.clears++;')
if "--ee-groups" in sys.argv:
    if "--forest-ee" not in sys.argv:
        raise ValueError("EE groups require --forest-ee")
    path=out/"indexed_forest.h"
    body=path.read_text().replace("forest_flush();",'ee_flush("collector",__LINE__);')
    body=once(body,"static void forest_flush(void);","static void forest_flush(void);\nstatic void ee_flush(const char*,unsigned);")
    body+=r"""
static void ee_flush(const char* source,unsigned line){
    if(forest.batches && forest.flips%8==0 && forest.flips>6000)
        fprintf(stderr,"[ee-group] %u %s %u kind=%u batches=%u mats=%u verts=%u next=%x write=%u screen=%u\n",
            forest.flips,source,line,battle_kind,forest.batches,forest.materials,forest.draw.vertex_count,
            texture_stage(0)->format_word,s_gpu.depth_write,screen.mode);
    forest_flush();
}
"""
    path.write_text(body)
    kernel=kernel.replace("forest_flush();",'ee_flush("kernel",__LINE__);')
if "--check-bc2-point" in sys.argv and "--bc2-point" not in sys.argv:
    raise ValueError("BC2 comparison requires --bc2-point")
if "--bc2-point" in sys.argv:
    if not clock_run or "--battle-speed" not in sys.argv:
        raise ValueError("BC2 point sampling requires the battle-speed clock diagnostic")
    if "--check-bc2-point" in sys.argv:
        kernel="#define TA_CHECK_BC2_POINT 1\n"+kernel
    kernel=once(kernel,'static void forest_raster(', '#include "bc2_point.h"\nstatic void forest_raster(')
    kernel=once(kernel,'    int early=forest_depth_test', '''    const Texture *pointBC2=NULL;
    if (double_modulate && combine && colors && signed_projective && !alpha_test &&
        s_gpu.sample_mask==1 && !filters[0].sampler.base && !s_gpu.depth_write &&
        s_gpu.blend_enable && s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA) {
        const Texture *tex=texture_stage(0);
        if(tex->valid && tex->color==0xe && (tex->width==128 || tex->width==64) &&
           tex->height==tex->width && tex->addr_u==1 && tex->addr_v==1)
            pointBC2=tex;
    }
    int early=forest_depth_test''')
    kernel=once(kernel,'            uint32_t fragment_argb = argb;', r'''            if (pointBC2) {
                float su=(w1*uv[0][0][0]+w2*uv[0][1][0]+w0*uv[0][2][0])/divisor;
                float sv=(w1*uv[0][0][1]+w2*uv[0][1][1]+w0*uv[0][2][1])/divisor;
                if (isfinite(su) && isfinite(sv)) {
                    unsigned u=nv2a_address_texel(su,pointBC2->width,1);
                    unsigned v=nv2a_address_texel(sv,pointBC2->height,1);
                    const float *rgba=forest_bc2_point(mem+pointBC2->offset,pointBC2->width,u,v);
                    uint32_t src=forest_bc2_color(rgba,colors,w1,w2,w0,divisor);
#ifdef TA_CHECK_BC2_POINT
                    static unsigned checks;
                    if ((checks++ & 255)==0) {
                        float t[4],d[4],out[4],weights[3]={w1,w2,w0};
                        uint32_t pixel;
                        if(!sample_projective_texture(pointBC2,su,sv,&pixel)) forest_fail("BC2 point sample");
                        nv2a_rc_unpack(pixel,t);
                        nv2a_projective_diffuse(colors,weights,divisor,d);
                        nv2a_rc_double_modulate(t,d,out);
                        if(src!=nv2a_rc_pack(out)) forest_fail("BC2 point mismatch");
                        if((checks&0xffffff)==1) fprintf(stderr,"[bc2-point] fragments=%u\n",checks);
                    }
#endif
                    ++s_smooth_fragments;
                    write_raster_fragment(mem,bpp,x,y,src,0,zeta_word,packed_depth);
                    continue;
                }
            }
            uint32_t fragment_argb = argb;''')
if standard or ("--ay8" in sys.argv and "--camera-blend" in sys.argv):
    kernel=once(kernel,'static uint32_t linear_twin(', '#ifdef TA_CAMERA_BLEND\n#include "camera_blend.h"\n#endif\nstatic uint32_t linear_twin(')
    kernel=once(kernel,'    fmt = tex->color;', """    fmt = tex->color;
#ifdef TA_CAMERA_BLEND
    if(fmt==0xb && tex->format_word==0x07710b29 && tex->width==128 && tex->height==128){
        const uint32_t *pal=camera_palette(tex);
        if(!pal) return 0;
        *argb=pal[mem[tex->offset+swizzle_offset(u,v,128,128)]];
        return 1;
    }
#endif""")
emit("forest.c", kernel)
if standard:
    source = (src / "nv2a/nv2a_pgraph_d3d11_projective.c").read_text()
    start = source.index("static const char projective_shader[]")
    end = source.index("static HRESULT read_surface", start)
    emit("projective_shader.inc", source[start:end])
    # CMake owns the link. Never read the diagnostic build or its object list.
    sys.exit(0)
log = build/"third_age_recomp.dir/Release/third_age_recomp.tlog/link.command.1.tlog"
args = log.read_text(encoding="utf-16").splitlines()[1:]
for flag, ext in [("OUT","exe"),("PDB","pdb"),("IMPLIB","lib")]:
    args[0], n = re.subn('/'+flag+':"[^"]+"',lambda _: f'/{flag}:"{out}/forest.{ext}"',args[0])
    if n!=1:
        raise RuntimeError(flag)
cross_poll="--cross-poll" in sys.argv
if cross_poll:
    if "--async-release" not in sys.argv or "--trace-gaps" in sys.argv or host:
        raise ValueError("Cross-poll requires the isolated async build")
    mem=(src/"kernel/xbox_memory_layout.c").read_text()
    mem=once(mem,"static DWORD WINAPI nv2a_ack_thread(LPVOID param)", '#include "cross_poll.h"\nstatic DWORD WINAPI nv2a_ack_thread(LPVOID param)')
    mem=once(mem,"    while (!InterlockedCompareExchange(&g_nv2a_ack_stop, 0, 0)) {", """    while (held_get.reg || !InterlockedCompareExchange(&g_nv2a_ack_stop, 0, 0)) {
        if(held_get.reg){
            resume_scan((volatile uint32_t*)((char*)regs+NV2A_USER_DMA_PUT));
            goto after_scan;
        }""")
    mem=once(mem,"                /* GET releases command memory", """                if(forest_pending()){
                    if(consumed==submitted && consumed!=old_get && *get==old_get){
                        held_get.start=old_get;
                        held_get.end=consumed;
                        held_get.reg=get;
                        ++held_get.carried;
                        continue;
                    }
                    forest_drain();
                }
                /* GET releases command memory""")
    mem=once(mem,"        fence_mirrors_tick(pattern_trace_enabled);","after_scan:\n        fence_mirrors_tick(pattern_trace_enabled);")
    (out/"cross_mem.c").write_text(mem)
    args.append(f'"{out}/cross_mem.obj"')
trace_gaps="--trace-gaps" in sys.argv
if trace_gaps:
    if not clock_run or host: raise ValueError("Gap tracing needs a clock run")
    mem=(src/"kernel/xbox_memory_layout.c").read_text()
    mem=once(mem,"            if (old_get != submitted) {", """
            gap_poll(old_get,submitted);
            if (old_get != submitted) {""")
    mem=once(mem,"uint32_t consumed = nv2a_pb_consume(old_get, submitted);",
             "uint32_t consumed = nv2a_pb_consume(old_get, submitted); gap_reset();")
    (out/"gap_mem.c").write_text('#include "gap_poll.h"\n'+mem)
    args.append(f'"{out}/gap_mem.obj"')
args.extend([f'"{out}/forest.obj"',f'"{out}/bridge.obj"',"d3d12.lib"])
if host:
    args.extend(f'"{out}/host_{name}.obj"' for name in ("scan","mem","time"))
if steady: args.append(f'"{out}/steady_video.obj"')
if indexed: args.append(f'"{out}/indexed_scan.obj"')
# The cached gameplay library may predate the separation of output mute
# from GP publication. Compile a private replacement object for this link.
apu=(src/"apu/apu_dsp.c").read_text()
if 'getenv("RECOMP_AUDIO_MUTE")' in apu:
    apu=once(apu,'        const char *mute = getenv("RECOMP_AUDIO_MUTE");\n','')
    apu=once(apu,'.publish = mute && !strcmp(mute, "1") && publish &&', '.publish = publish &&')
if apu.count('.publish = publish && !strcmp(publish, "1")')!=1:
    raise RuntimeError("Unexpected gameplay GP publication contract")
def rate_source(vp):
    vp=once(vp,"static void voice_reset_filters(",(here/"voice_rate.h").read_text()+
        "\nstatic VoiceRate voice_rates[MCPX_HW_MAX_VOICES];\nstatic void voice_reset_filters(")
    vp=once(vp,"        voice_reset_filters(d, (uint16_t)selected_handle);",
        "        voice_reset_filters(d, (uint16_t)selected_handle);\n        memset(&voice_rates[selected_handle],0,sizeof(VoiceRate));")
    vp=once(vp,"void mcpx_apu_vp_reset(MCPXAPUState *d)\n{",
        "void mcpx_apu_vp_reset(MCPXAPUState *d)\n{\n    memset(voice_rates,0,sizeof(voice_rates));")
    vp=once(vp,"if (cbo >= ebo)", "if (cbo > ebo)")
    start=vp.rindex("/* ===",0,vp.index("Voice resampling (simplified"))
    stop=vp.index("static void voice_process(",start)
    vp=vp[:start]+(here/"voice_pull.h").read_text()+vp[stop:]
    # A final fetch can retire the voice. Mix the valid prefix once.
    start=vp.index("        for (int sample_count = 0;",vp.index("static void voice_process("))
    stop=vp.index("    /* Get volume bins */",start)
    return vp[:start]+"""        int valid = voice_resample(d,v,samples,NUM_SAMPLES_PER_FRAME,rate);
        if (valid <= 0) return;
        memset(samples+valid,0,(NUM_SAMPLES_PER_FRAME-valid)*sizeof(*samples));
    }

"""+vp[stop:]

custom_voice = "--voice-levels" in sys.argv or "--voice-resample" in sys.argv
if custom_voice:
    vp=(src/"apu/apu_vp.c").read_text()
    if "--voice-resample" in sys.argv:
        vp=rate_source(vp)
if "--voice-levels" in sys.argv:
    vp=once(vp,"static void voice_process(",(here/"voice_levels.h").read_text()+"\nstatic void voice_process(")
    vp=once(vp,"    /* Mix into bins */","    float levelGain[8];\n    /* Mix into bins */")
    vp=once(vp,"        g *= attenuate(vol[b]) / hr;","        g *= attenuate(vol[b]) / hr;\n        if(levelSample) levelGain[b]=g;")
    vp=once(vp,"    /* VP monitor mix */","""    if(levelSample)
        level_write(v,voice_get_mask(d,v,NV_PAVS_VOICE_CUR_PSL_START,NV_PAVS_VOICE_CUR_PSL_START_BA),
            voice_get_mask(d,v,NV_PAVS_VOICE_PAR_NEXT,NV_PAVS_VOICE_PAR_NEXT_EBO),
            voice_get_mask(d,v,NV_PAVS_VOICE_PAR_OFFSET,NV_PAVS_VOICE_PAR_OFFSET_CBO),
            stereo | (multipass<<1) | (voice_get_mask(d,v,NV_PAVS_VOICE_CFG_FMT,NV_PAVS_VOICE_CFG_FMT_LOOP)<<2) |
            (voice_get_mask(d,v,NV_PAVS_VOICE_CFG_FMT,NV_PAVS_VOICE_CFG_FMT_DATA_TYPE)<<3),
            ea_value,bin,levelGain,samples);
    /* VP monitor mix */""")
    vp=once(vp,"    unsigned active_voices =","    level_begin();\n    unsigned active_voices =")
    vp=once(vp,"                voice_process(d,","""                if(levelSample){
                    levelActive++;
                    levelPaused+=voice_get_mask(d,v,NV_PAVS_VOICE_PAR_STATE,NV_PAVS_VOICE_PAR_STATE_PAUSED)!=0;
                }
                voice_process(d,""")
    vp+="""
void ta_level_mix(float mix[][32],int all){
    if(!levelSample) return;
    float out[32][2]={{0}},gains[8]={0};
    int route[8]={0};
    for(int b=0;b<(all?32:2);b++)
        for(int i=0;i<32;i++) out[i][b&1]+=mix[b][i];
    level_write(256,levelActive,levelPaused,0,all,0,route,gains,out);
}
"""
    apu=once(apu,"    if (d->monitor.point != MCPX_APU_DEBUG_MON_VP) {","""    extern void ta_level_mix(float mix[][32],int all);
    ta_level_mix(mixbins,mcpx_apu_mixdown_all());
    if (d->monitor.point != MCPX_APU_DEBUG_MON_VP) {""")
    if "--sound-calls" in sys.argv:
        vp=once(vp,"static void fe_method(",(here/"voice_calls.h").read_text()+"\nstatic void fe_method(")
        vp=once(vp,"    d->regs[NV_PAPU_FEDECMETH] = method;", """    ta_sound_call(0,method,argument,d->regs[NV_PAPU_FECV]);
    d->regs[NV_PAPU_FEDECMETH] = method;""")
        vp=once(vp,"    /* Low-pass filter */","""    if(levelSample){
        int empty[8]={0}; float zero[8]={0};
        level_write(512+v,0,0,0,0,ea_value,empty,zero,samples);
    }
    /* Low-pass filter */""")
        unit=(base/"source/src/recomp/gen/recomp_0013.c").read_text()
        entries=set()
        def inject(m):
            addr=int(m[1],16)
            if not 0x21c3e0<=addr<0x22546c: return m[0]
            entries.add(addr)
            return m[0]+f"\n    if(esp>=0x10000 && esp<=0x3fffff4) ta_sound_call(0x{addr:X},MEM32(esp),MEM32(esp+4),MEM32(esp+8)); else ta_sound_call(0x{addr:X},0,0,0);"
        unit=re.sub(r'g_current_guest_function = 0x([0-9A-Fa-f]+)u;',inject,unit)
        assert entries and entries=={int(k,16) for k in re.findall(r"void sub_([0-9A-Fa-f]+)\(void\)\s*\{",unit) if 0x21c3e0<=int(k,16)<0x22546c}
        print("DSOUND sites",len(entries))
        unit="extern void ta_sound_call(unsigned,unsigned,unsigned,unsigned);\n"+unit
        (out/"sound_calls.c").write_text(unit)
        old=r"THIRD_AGE_RECOMP.DIR\RELEASE\RECOMP_0013.OBJ"
        args[args.index(old)]=f'"{out}/sound_calls.obj"'
if custom_voice:
    (out/"forest_voice.c").write_text(vp)
    args.append(f'"{out}/forest_voice.obj"')
if "--voice-stereo" in sys.argv:
    # Only the separate VP fallback output. GP/EP and the original bins
    # continue to see unmodified guest data.
    apu=once(apu,"static int mcpx_apu_mixdown_all(void)",
        '#include <math.h>\n'+(here/"voice_stereo.h").read_text()+
        "\nstatic TA_Stereo ta_stereo;\nstatic int mcpx_apu_mixdown_all(void)")
    apu=once(apu,"void mcpx_apu_dsp_init(MCPXAPUState *d)\n{","void mcpx_apu_dsp_init(MCPXAPUState *d)\n{\n    ta_stereo.attenuation=0;")
    i=apu.index("            float left, right;",apu.index("if (d->monitor.point != MCPX_APU_DEBUG_MON_VP)"))
    j=apu.index("            /* Clamp",i)
    i=apu.rindex("            /* Bins 2..31",0,i)
    body="""            float dry[2], stereo[2], speakers[6];
            for(int b=0;b<6;b++) speakers[b]=mixbins[b][i];
            ta_stereo_pair(&ta_stereo,speakers,1,dry,stereo);
            float left=stereo[0],right=stereo[1];
"""
    if "--voice-levels" in sys.argv:
        body+="""
            extern void ta_level_pair(int i,float dry[2],float stereo[2]);
            ta_level_pair(i,dry,stereo);
"""
        with (out/"forest_voice.c").open("a") as f:
            f.write("""
void ta_level_pair(int i,float dry[2],float stereo[2]){
    static float raw[32][2],out[32][2];
    if(!levelSample) return;
    memcpy(raw[i],dry,sizeof(raw[i]));
    memcpy(out[i],stereo,sizeof(out[i]));
    if(i==31){
        float gains[8]={0}; int route[8]={0};
        level_write(257,0,0,0,0,0,route,gains,raw);
        level_write(258,0,0,0,0,0,route,gains,out);
    }
}
""")
    apu=apu[:i]+body+apu[j:]
(out/"forest_apu.c").write_text(apu)
args.append(f'"{out}/forest_apu.obj"')
(out/"forest.rsp").write_text("\n".join(args))
dev = Path(r"C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat")
common = f'/c /nologo /O2 /MD /DNDEBUG /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I"{here}" /I"{src}/nv2a"'
if "--live-vp" in sys.argv:
    common+=" /DTA_LIVE_VP=1"
    if "--check-vp" in sys.argv: common+=" /DTA_CHECK_VP=1"
if "--compact-fixed" in sys.argv:
    if "--fixed-gpu" not in sys.argv: raise ValueError("Requires fixed GPU")
    common+=" /DTA_COMPACT_FIXED=1"
if "--reuse-transform" in sys.argv:
    if "--compact-fixed" not in sys.argv or "--ay8" not in sys.argv or "--coalesce" in sys.argv:
        raise ValueError("Use compact AY8 without coalescing")
    common+=" /DTA_REUSE_TRANSFORM=1"
    shader_path=out/"live_shader.inc"
    shader_path.write_text(once(shader_path.read_text(),'R"vp(', 'R"vp(\n#define TA_REUSE_TRANSFORM 1\n'))
if "--compare-fixed-gpu" in sys.argv and "--fixed-gpu" not in sys.argv:
    raise ValueError("Comparison requires fixed GPU")
if "--fixed-gpu" in sys.argv:
    if "--live-vp" not in sys.argv or any(v in sys.argv for v in ("--check-vp","--profile-rcp")):
        raise ValueError("Use standalone live fixed GPU mode")
    if joint:
        if "--compact-fixed" not in sys.argv or "--compare-fixed-gpu" in sys.argv:
            raise ValueError("Joint fixed profiling requires compact timing mode")
        common+=" /DTA_COMPACT_TIMING=1"
    common+=" /DTA_FIXED_GPU=1"
    if "--compare-fixed-gpu" in sys.argv: common+=" /DTA_COMPARE_FIXED_GPU=1"
if "--profile-rcp" in sys.argv:
    if "--live-vp" not in sys.argv or "--check-vp" in sys.argv:
        raise ValueError("Reciprocal profiling needs timing-mode live VP")
    common+=" /DTA_PROFILE_RCP=1"
if "--narrow-batches" in sys.argv: common+=" /DTA_NARROW_BATCHES=1"
if "--translated-rc" in sys.argv:
    if not clock_run or not any(x in sys.argv for x in ("--battle","--battle-speed")):
        raise ValueError("Translated RC requires a battle clock diagnostic")
    from nv2a_hlsl import combiner
    # The depth path in forest.h requires nv2a_rc_is_double_modulate.
    rc=combiner(1,1,0x08040000,0x18140000,0x10c00,0x10c00,12,0x1c80)
    (out/"translated_rc.inc").write_text('R"rc('+rc+')rc"')
    common+=" /DTA_TRANSLATED_RC=1"
if "--ay8" in sys.argv:
    common+=" /DTA_AY8=1"
    if "--verify-ay8" in sys.argv: common+=" /DTA_VERIFY_AY8=1"
if "--resident-check" in sys.argv:
    if "--reuse-transform" not in sys.argv or "--compare-fixed-gpu" in sys.argv:
        raise ValueError("Use reuse-transform timing build")
    common+=" /DTA_RESIDENT_CHECK=1"
    if "--verify-resident" in sys.argv: common+=" /DTA_VERIFY_RESIDENT=1"
if "--async-release" in sys.argv:
    if "--resident-check" not in sys.argv or any(x in sys.argv for x in ("--verify-resident","--profile-rcp","--joint-profile","--check-vp")):
        raise ValueError("Async requires isolated resident build")
    common+=" /DTA_ASYNC=1"
    if "--verify-async" in sys.argv: common+=" /DTA_VERIFY_ASYNC=1"
if "--verify-blend" in sys.argv and "--camera-blend" not in sys.argv:
    raise ValueError("--verify-blend requires --camera-blend")
if "--camera-blend" in sys.argv:
    if "--batch-local" not in sys.argv or "--blend-trace" in sys.argv:
        raise ValueError("Use separate batch-local candidate")
    common+=" /DTA_CAMERA_BLEND=1"
    if "--release-cost" in sys.argv: common+=" /DTA_RELEASE_COST=1"
    if "--target-regions" in sys.argv:
        if "--early-targets" not in sys.argv: raise ValueError("Regions require early targets")
        common+=" /DTA_TARGET_REGIONS=1"
    if "--early-targets" in sys.argv:
        if "--split-uploads" in sys.argv or "--async-release" not in sys.argv:
            raise ValueError("Early targets require async release without split uploads")
        common+=" /DTA_EARLY_TARGETS=1"
    if "--split-uploads" in sys.argv: common+=" /DTA_SPLIT_UPLOADS=1"
    if "--verify-blend" in sys.argv: common+=" /DTA_VERIFY_BLEND=1"
if "--target-watch" in sys.argv:
    if "--address-targets" not in sys.argv: raise ValueError("Requires address cache")
    common+=" /DTA_TARGET_WATCH=1"
if "--vertex-bounds" in sys.argv:
    if "--lean-draws" not in sys.argv: raise ValueError("Requires lean draws")
    common+=" /DTA_VERTEX_BOUNDS=1"
if "--lean-draws" in sys.argv:
    if "--compact-submit" not in sys.argv or "--check-vp" in sys.argv or "--compare-fixed-gpu" in sys.argv:
        raise ValueError("Requires compact indexed gameplay path without stream output")
    common+=" /DTA_LEAN_DRAWS=1"
if "--ee-materials" in sys.argv:
    if "--forest-ee" not in sys.argv:
        raise ValueError("EE materials require --forest-ee")
    common+=" /DTA_EE_MATERIALS=1"
if "--ee-submit" in sys.argv:
    if not all(x in sys.argv for x in ("--forest-ee","--compact-submit","--early-targets","--transfer-cache")) or any(x in sys.argv for x in ("--depth-first","--schedule-depth")):
        raise ValueError("EE submission needs compact early targets without competing split policies")
    common+=" /DTA_EE_SUBMIT=1"
if "--forest-ee" in sys.argv:
    if "--camera-blend" not in sys.argv or "--battle-speed" not in sys.argv:
        raise ValueError("--forest-ee requires camera blend and battle speed")
    common+=" /DTA_FOREST_EE=1"
if "--wide-depth" in sys.argv:
    common+=" /DTA_WIDE_DEPTH=1"
if "--depth-first" in sys.argv:
    if "--vertex-bounds" not in sys.argv or {"--proved-clear","--schedule-cost"} & set(sys.argv):
        raise ValueError("Depth-first requires vertex bounds without alternate clear or schedule instrumentation")
    common+=" /DTA_DEPTH_FIRST=1"
if "--compact-submit" in sys.argv:
    if not {"--address-targets","--early-targets"}.issubset(sys.argv):
        raise ValueError("Requires early address targets")
    common+=" /DTA_COMPACT_SUBMIT=1"
if "--proved-clear" in sys.argv:
    if "--address-targets" not in sys.argv: raise ValueError("Requires address cache")
    common+=" /DTA_PROVED_CLEAR=1"
if "--address-targets" in sys.argv:
    needed={"--transfer-cache","--target-regions","--async-release","--live-vp","--resident-check","--sync-runs"}
    if not needed.issubset(sys.argv) or "--verify-resident" in sys.argv:
        raise ValueError("Use full async replay with address targets")
    common+=" /DTA_ADDRESS_TARGETS=1"
if "--quiet-clock" in sys.argv: common+=" /DTA_QUIET_CLOCK=1"
if "--strip-loads" in sys.argv:
    if "--linear-strip" not in sys.argv: raise ValueError("Requires linear strips")
    common+=" /DTA_STRIP_LOADS=1"
if "--linear-strip" in sys.argv:
    if "--sync-runs" not in sys.argv: raise ValueError("Requires sync runs")
    common+=" /DTA_LINEAR_STRIP=1"
if "--pace-cost" in sys.argv: common+=" /DTA_PACE_COST=1"
if "--reuse-slot" in sys.argv:
    if "--transfer-cache" not in sys.argv: raise ValueError("Requires transfer cache")
    common+=" /DTA_REUSE_SLOT=1"
if "--sync-regions" in sys.argv:
    if not {"--transfer-cache","--target-regions","--async-release"}.issubset(sys.argv):
        raise ValueError("Requires cached transfers and asynchronous target regions")
    common+=" /DTA_SYNC_REGIONS=1"
if "--schedule-depth" in sys.argv:
    if "--transfer-cache" not in sys.argv or "--early-notify" in sys.argv:
        raise ValueError("Use transfer cache with normal fence notification")
    common+=" /DTA_SCHEDULE_DEPTH=1"
if "--early-notify" in sys.argv:
    if "--transfer-cache" not in sys.argv: raise ValueError("Requires transfer cache")
    common+=" /DTA_EARLY_NOTIFY=1"
if "--schedule-cost" in sys.argv:
    if not {"--transfer-cache","--release-cost"}.issubset(sys.argv): raise ValueError("Scheduling requires transfer and release timing")
    common+=" /DTA_SCHEDULE_COST=1"
if "--transfer-cache" in sys.argv:
    if "--texture-index" not in sys.argv: raise ValueError("Transfer cache requires texture-index build")
    common+=" /DTA_TRANSFER_CACHE=1"
if "--sync-runs" in sys.argv:
    if "--group-runs" not in sys.argv: raise ValueError("Synchronous packing requires group runs")
    common+=" /DTA_SYNC_RUNS=1"
if "--group-runs" in sys.argv:
    if "--strip-work" not in sys.argv: raise ValueError("Grouped runs require strip work")
    common+=" /DTA_GROUP_RUNS=1"
if "--draw-cost" in sys.argv:
    if not {"--release-cost","--strip-work"}.issubset(sys.argv): raise ValueError("Draw cost requires strip and release timing")
    common+=" /DTA_DRAW_COST=1"
if "--strip-work" in sys.argv: common+=" /DTA_STRIP_WORK=1"
if "--batch-local" in sys.argv:
    if "--fast-clip" not in sys.argv or transition: raise ValueError("Requires standalone fast clip")
    common+=" /DTA_BATCH_LOCAL=1"
if "--fast-clip" in sys.argv:
    if "--pack-fixed" not in sys.argv: raise ValueError("Requires --pack-fixed")
    common+=" /DTA_FAST_CLIP=1"
    shader_path.write_text(once(shader_path.read_text(),'R"vp(', 'R"vp(\n#define TA_FAST_CLIP 1\n'))
if "--pack-fixed" in sys.argv:
    if "--async-release" not in sys.argv or cross_poll or "--stage-cost" in sys.argv:
        raise ValueError("Packing needs isolated async mode")
    common+=" /DTA_PACK_FIXED=1"
if "--stage-cost" in sys.argv:
    if "--async-release" not in sys.argv or cross_poll or "--verify-async" in sys.argv:
        raise ValueError("Stage replay needs standalone async mode")
    common+=" /DTA_STAGE_COST=1"
if "--blend-trace" in sys.argv and "--batch-local" not in sys.argv:
    raise ValueError("Trace requires batch-local")
if cross_poll: common+=" /DTA_CROSS_POLL=1"
if steady: common+=" /DTA_STEADY=1 /Ob3"
common += f" /DTA_CHAIN={residency if not control else -1}"
cmd = f'call "{dev}" -arch=x64 -no_logo && cl {common} /std:c11 /I"{src}" /I"{src}/kernel" /D_CRT_SECURE_NO_WARNINGS forest.c'
if steady: cmd+=f' /I"{src}/video" steady_video.c'
if indexed: cmd+=" indexed_scan.c"
if cross_poll: cmd+=" cross_mem.c"
if trace_gaps: cmd+=" gap_mem.c"
if host: cmd+=" host_scan.c host_mem.c host_time.c"
cmd += (f' && cl /c /nologo /O2 /MD /fp:precise /std:c11 /DWIN32 /D_WINDOWS /DNDEBUG'
        f' /D_CRT_SECURE_NO_WARNINGS /D_USE_MATH_DEFINES /DWIN32_LEAN_AND_MEAN /DNOMINMAX'
        f' /I"{src}/apu" /I"{src}/nv2a" /I"{src}/apu/dsp" /I"{src}" forest_apu.c')
if custom_voice: cmd+=" forest_voice.c"
if "--sound-calls" in sys.argv:
    assert "--voice-levels" in sys.argv
    cmd+=f' && cl /c /nologo /O2 /Ob2 /bigobj /std:c11 /MD /fp:precise /DNDEBUG /DWIN32 /D_WINDOWS /DWIN32_LEAN_AND_MEAN /DNOMINMAX /W1'
    for inc in [base/"source/src/recomp/gen",base/"source/src",base/"source/src/recomp",src.parent/"include",src,*(src/k for k in ("kernel","d3d","audio","apu","input","usb","nv2a","video"))]:
        cmd+=f' /I"{inc}"'
    cmd+=" sound_calls.c"
cmd += f' && cl {common} /std:c++17 /EHsc /I. "{bridge}"'
cmd += f' && cd /d "{build}" && link @"{out}/forest.rsp"'
subprocess.run(cmd,cwd=out,shell=True,check=True)

import shutil
binary="forest_clock.exe" if clock_run else "forest_tutorial.exe" if tutorial else "forest_steady.exe" if steady else "forest_pace.exe" if pace else "forest_indexed.exe" if indexed else "forest_host.exe" if host else "forest_barriers.exe" if control else f"forest_chain{residency}.exe" if residency else "forest_profile.exe" if "--profile" in sys.argv else "forest_blends.exe" if "--blends" in sys.argv else "forest_depth.exe" if "--depth" in sys.argv else "forest_resident.exe"
if trace_gaps: binary="forest_gap.exe"
if "--geometry" in sys.argv: binary="forest_geometry.exe"
if "--fixed-cache" in sys.argv or "--check-fixed" in sys.argv: binary="forest_fixed.exe"
if any(x in sys.argv for x in ("--shader-control","--shader-capture","--translated-rc","--live-vp")): binary="forest_shaders.exe"
if "--profile-rcp" in sys.argv: binary="forest_rcp.exe"
if "--joint-profile" in sys.argv: binary="forest_joint.exe"
if "--fixed-gpu" in sys.argv: binary="forest_fixed_gpu.exe"
if "--compact-fixed" in sys.argv: binary="forest_compact.exe"
if "--compact-fixed" in sys.argv and joint: binary="forest_compact_profile.exe"
if "--release-trace" in sys.argv: binary="forest_release.exe"
if "--ay8" in sys.argv: binary="forest_camera.exe" if "--camera-blend" in sys.argv else "forest_blend_trace.exe" if "--blend-trace" in sys.argv else "forest_local.exe" if "--batch-local" in sys.argv else "forest_transition.exe" if "--transition-profile" in sys.argv else "forest_clip.exe" if "--fast-clip" in sys.argv else "forest_pack.exe" if "--pack-fixed" in sys.argv else "forest_stage.exe" if "--stage-cost" in sys.argv else "forest_cross.exe" if cross_poll else "forest_async.exe" if "--async-release" in sys.argv else "forest_resident_check.exe" if "--resident-check" in sys.argv else "forest_reuse.exe" if "--reuse-transform" in sys.argv else "forest_coalesce.exe" if "--coalesce" in sys.argv else "forest_ay8.exe"
shutil.copy2(out/"forest.exe",build/"Release"/binary)
