"""Prepare the D3D12 sources for the two supported build directories."""
import argparse
from pathlib import Path

root = Path(__file__).resolve().parents[1]
here = root / "src/d3d12"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--combat-candidate", action="store_true")
parser.add_argument("--gameplay", action="store_true")
args = parser.parse_args()
work = root / "build" / ("gameplay" if args.gameplay else "combat-candidate" if args.combat_candidate else "repro")
src = work / "xbox/src"
out = work / "gpu"
out.mkdir(exist_ok=True)


def emit(name, data):
    path = out / name
    if not path.exists() or path.read_text() != data:
        path.write_text(data)


def once(src, key, replacement):
    if src.count(key) != 1:
        raise ValueError(key)
    return src.replace(key, replacement)


kernel = (src / "kernel/nv2a_pb_exec.c").read_text()
# Transform only the staged kernel. All these reads follow forest.h.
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
# Raster setup may fetch vertices before forest_begin checks texture aliases.
key="static void raster_batch(void)\n{"
assert kernel.count(key)==1
kernel=kernel.replace(key,key+"\n    forest_vertex_barrier();")
for event in ("case NV097_WAIT_FOR_IDLE:","case 0x1D70: {"):
    if kernel.count(event)!=1: raise ValueError(event)
    kernel=kernel.replace(event,event+" if(forest.batches) ++forest.barriers; forest_flush();")
kernel=kernel.replace('#include "nv2a_projective_clip.h"', '#include "nv2a_projective_clip.h"\n#include "forest_clip.h"')
call="nv2a_clip_triangle(vertices, bounds, clipped)"
assert kernel.count(call)==1
kernel=kernel.replace(call,"forest_clip(vertices, bounds, clipped)")
kernel="#define TA_BLEND_GPU 1\n"+kernel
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
scan=once(scan,'uint32_t nv2a_pb_consume(', 'extern void forest_scan(int);\nuint32_t nv2a_pb_consume(')
scan=once(scan,'    uint32_t consumed = nv2a_push_run','    forest_scan(1);\n    uint32_t consumed = nv2a_push_run')
scan=once(scan,'    return consumed;', '    forest_scan(0); return consumed;')
header=header.replace('if (forest.sample==1) fprintf','if (forest.paired && forest.sample==1) fprintf')
emit("indexed_scan.c", '#include <stdlib.h>\n'+scan)
kernel=once(kernel,'if (s_gpu.tris_drawn && (s_gpu.tris_drawn % 500) == 0)',
    'static unsigned last_report; if (s_gpu.tris_drawn && s_gpu.tris_drawn!=last_report && (s_gpu.tris_drawn % 500) == 0 && (last_report=s_gpu.tris_drawn))')
kernel=once(kernel,'if ((s_gpu.draws % 200) == 0)','if ((s_gpu.draws % 10000) == 0)')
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
kernel=once(kernel,'void nv2a_pb_exec_report(void)\n{','void nv2a_pb_exec_report(void)\n{\n    if (forest.sample && forest.sample<180) return;')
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
header=header.replace('forest_pacing(forest.sample,forest.flips);','')
header=header.replace('forest.paired ? forest.sample<=48 : forest.sample==180','0')
kernel="#define TA_BATTLE_SPEED 1\n"+kernel
header=once(header,'extra==3 || forest.flips%97==0', 'extra==3 || 0')
header=once(header,'!forest.paired && forest.flips%97 ?', '!forest.paired ?')
kernel="#define TA_BATTLE 1\n"+kernel
header=once(header,"forest.paired ? forest.planes[0] :", "battle_check ? battle_copy[0] : forest.paired ? forest.planes[0] :")
header=once(header,"forest.paired ? forest.planes[1] :", "battle_check ? battle_copy[1] : forest.paired ? forest.planes[1] :")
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
# Ignore only identical pure state setters. No release, wait,
# clear or flip is elided. Pitch compares both packed fields.
for field,value in (("format","s_gpu.format"),("pitch","(s_gpu.pitch | ((uint32_t)s_gpu.zeta_pitch<<16))"),
                    ("zeta_handle","s_gpu.zeta_handle"),("zeta_offset","s_gpu.zeta_offset"),
                    ("color_offset","s_gpu.color_offset")):
    key="forest_flush(); s_gpu."+field+" = param"
    guard="if("+value+"!=param) "
    guard="\n#ifdef TA_COMBAT_EFFECTS\n"+guard+"\n#endif\n"
    kernel=once(kernel,key,guard+key)
header=once(header, "++forest.flips;", r"""++forest.flips;
    if (forest.enabled && forest.groups && !((forest.sample ? forest.sample : forest.flips) % 120))
        fprintf(stderr,"[D3D12] flip=%u draws=%u groups=%u\n",forest.flips,forest.draws,forest.groups);""")
header=once(header,"if (!FOREST_OPTION(TA_FOREST_DIR)) return;",
            "if (!FOREST_OPTION(TA_D3D12)) return;")
emit("indexed_forest.h", 'extern void indexed_report(unsigned);\n'+header)
kernel=kernel.replace('"forest.h"','"indexed_forest.h"')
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
# Preserve the pinned kernel sources.
kernel=once(kernel, "    uint32_t color_write_disabled;",
            "    uint32_t color_write_disabled, stencil_enabled;")
kernel=once(kernel, "    case 0x030C: s_gpu.depth_enabled = param != 0; return;",
            """    case 0x032C: s_gpu.stencil_enabled = param != 0; return;
    case 0x030C: s_gpu.depth_enabled = param != 0; return;""")
kernel=once(kernel, '#include "indexed_forest.h"',
            '#include "indexed_forest.h"\n#include "depth_only.h"\n#include "menu_pass.h"')
kernel=once(kernel, """        if (honor_mask) s_gpu.color_write_disabled = ~nv2a_color_write_mask(param);
        else note_unhandled(method, param);""",
            """        // The outpost bloom pass draws silhouettes into destination alpha.
        const int alpha_only = forest.outpost && nv2a_color_write_mask(param)==0xff000000u;
        s_gpu.color_write_disabled = depth_only_disabled_channels(param, honor_mask || alpha_only);""")
# CLEAR_SURFACE has independent R/G/B/A bits. An alpha clear before
# bloom must leave the scene visible to the subsequent additive pass.
kernel=once(kernel, """            for (x = 0; x <= x1 - x0; x++)
                p[x] = s_gpu.clear_color;""", """            if ((param & NV097_CLEAR_COLOR_MASK) == NV097_CLEAR_COLOR_MASK) {
                for (x = 0; x <= x1 - x0; x++) p[x] = s_gpu.clear_color;
            } else {
                uint32_t lanes = ((param & 0x10u) ? 0x00ff0000u : 0) |
                                 ((param & 0x20u) ? 0x0000ff00u : 0) |
                                 ((param & 0x40u) ? 0x000000ffu : 0) |
                                 ((param & 0x80u) ? 0xff000000u : 0);
                for (x = 0; x <= x1 - x0; x++)
                    p[x] = nv2a_mask_color(p[x], s_gpu.clear_color, lanes);
            }""")
# Only a position is needed when no fragment test can consume color.
# A previous draw may still have a sampler or a combiner bound.
kernel=once(kernel, "    if(s_gpu.combiner.configured && !s_gpu.combiner_ready) {",
            """    if(s_gpu.combiner.configured && !s_gpu.combiner_ready &&
       !((projective || (program_opt_in && programmable_position())) && depth_only_eligible())) {""")
kernel=once(kernel, "    unsigned mask = s_gpu.combiner_ready ? s_gpu.sample_mask : s_gpu.tex.valid ? 1u : 0u;",
            """    unsigned mask = depth_only.target ? 0u :
        s_gpu.combiner_ready ? s_gpu.sample_mask : s_gpu.tex.valid ? 1u : 0u;""")
kernel=once(kernel, "                   mask != 0 || s_gpu.combiner_ready, zeta);",
            "                   !depth_only.target && (mask != 0 || s_gpu.combiner_ready), zeta);")
kernel=once(kernel, "        raster_program_projective(indices, zeta);",
            """        raster_program_projective(indices, zeta);
        return;
    }
    if (depth_only.target) {
        const uint32_t indices[3] = {i0, i1, i2};
        raster_projective(indices, argb, NULL, zeta);""")
kernel=once(kernel, "forest_begin(projective,zeta);",
            "if (!depth_only_begin(projective,zeta) && !menu_begin(projective,zeta)) forest_begin(projective,zeta);")
kernel=once(kernel, "    forest_before_triangle();", """    if (depth_only.target) {
        depth_only_triangle(a,b,c,depth,zeta);
        return;
    }
    if (menu.mode && menu_triangle(a,b,c,argb,uv,reciprocal_w,depth,colors)) return;
    forest_before_triangle();""")
kernel=once(kernel, "    forest_end(zeta);", "    depth_only_end();\n    menu_end();\n    forest_end(zeta);")
kernel=once(kernel, """    s_gpu.tris_drawn++;
    s_gpu.drawn_offset = s_gpu.color_offset;""", """    s_gpu.tris_drawn++;
    if (s_gpu.color_write_disabled == UINT32_MAX) return;
    s_gpu.drawn_offset = s_gpu.color_offset;""")
# The same menu draw can reach the scalar rasterizer with screen passes
# disabled or with the software renderer. Keep its filter and coverage in sync.
kernel=once(kernel, "    const int top_left = edge_opt_in && reciprocal_w && depth;",
            """    const uint32_t *glow = combine && !reciprocal_w && !depth && !colors
        ? menu_glow_source(a,b,c,uv) : NULL;
    const int top_left = glow || (edge_opt_in && reciprocal_w && depth);""")
kernel=once(kernel, "                    int sampled = filters[stage].sampler.base",
            """                    if (glow) {
                        nv2a_rc_unpack(menu_glow_sample(glow,su,sv), textures[stage]);
                        continue;
                    }
                    int sampled = filters[stage].sampler.base""")
emit("forest.c", kernel)
source = (src / "nv2a/nv2a_pgraph_d3d11_projective.c").read_text()
start = source.index("static const char projective_shader[]")
end = source.index("static HRESULT read_surface", start)
emit("projective_shader.inc", source[start:end])
