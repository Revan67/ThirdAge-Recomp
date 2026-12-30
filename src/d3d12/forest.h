#include "forest_options.h"
#include "nv2a_pgraph_d3d11_projective.h"
#include <time.h>
extern double forest_submit(const PgraphProjectiveDraw*,const PgraphProjectiveVertex*,
                            const uint8_t*const*,uint32_t*,uint32_t*,unsigned,const unsigned*,unsigned,const unsigned*,float,unsigned,
                            const PgraphProjectiveDraw*,const float*,unsigned,unsigned);
static struct {
    int enabled, collecting, ready, paired, outpost;
    uint8_t *zeta;
    uint32_t shadow[2][2][640*480];
    unsigned sample, flips;
    uint32_t offset, pitch;
    PgraphProjectiveDraw draw;
    PgraphProjectiveVertex vertices[60000];
    uint32_t planes[2][608*464];
    const uint8_t *textures[24];
    // Small indexed strips can exhaust draw metadata well before vertices.
    // No change to vertex/material limits or guest publication barriers.
    unsigned slots[2048], counts[2048], batches, materials, first, horse, groups, draws, largest, active;
    uint8_t copies[24][131072];
    unsigned blend, blended[3];
    float bias;
    unsigned mipDraws, mipTris;
    PgraphProjectiveDraw states[24];
    float biases[24];
    unsigned barriers, aliases, omitted, overlay, cuts[2], splitCount, joined;
    unsigned blendMask, bc3Mask, bc3Draws, mixed, switches;
    double gpu_us;
    uint64_t hash;

} forest;

static void forest_fail(const char *why) {
    fprintf(stderr,"[forest] fault=%s\n",why);
    fflush(stderr);
    exit(41);
}

static void forest_transfer(uint8_t *zeta,int publish);
static void forest_flush(void);
#ifdef TA_BATCH_LOCAL
#include "group_material.h"
#endif
// Screen-space X8R8G8B8. Publish before any consumer or surface change.
// Keep the small intermediate separate from the horse/flip landmark.
static struct {
    unsigned mode, src, dst, small, count[4];
#if TA_CHAIN >= 2
    unsigned chain, merged;
    PgraphProjectiveDraw pass[2];
    uint32_t smallCopy[256*256], largeCopy[640*480], split[608*464];
#endif
    uint32_t reference[256*256], hybridControl[256*256], flatControl[640*464];
    uint32_t scratch[2][256*256], source[640*480];
} screen;

#ifdef TA_BLEND_GPU
static unsigned overlay_draws;
static uint32_t overlay_check[2][608*464];
static void overlay_snapshot(int depth) {
    if (!forest.paired) return;
    for (int p=0;p<=depth;p++) for (unsigned y=0;y<464;y++)
        memcpy(overlay_check[p]+608*y,forest.shadow[0][p]+640*y,608*4);
}
#endif

// The horse marker is absent from the confrontation. Match the actual
// screen material and active destination instead of requiring that marker.
static int battle_screen(void) {
#ifdef TA_BATTLE
    const Texture *t=texture_stage(0);
    return forest.enabled && forest.active && forest.sample && !forest.ready &&
        !forest.paired && !s_gpu.alpha_enabled && t->format_word==0x11e29 &&
        (t->filter&0x0fff0000)==0x02060000;
#else
    return 0;
#endif
}
static int screen_check;
static unsigned particle_factor;
static uint32_t screen_input[608*464];
static unsigned screen_mode(int projective) {
    const Texture *t=texture_stage(0);
#ifdef TA_BLEND_GPU
    if (forestOptions.screenPasses && forest.enabled && forest.active && forest.ready &&
        !projective && !s_gpu.sample_mask && s_gpu.combiner_ready && !s_gpu.combiner.shader &&
        s_gpu.idx_count==4 && !s_gpu.alpha_enabled && s_gpu.blend_enable &&
        s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA && s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA &&
        s_gpu.blend_equation==NV097_BLEND_FUNC_ADD && s_gpu.depth_func==0x207 &&
        !s_gpu.color_write_disabled && surface_bpp()==4 && s_gpu.pitch==2560 &&
        s_gpu.clip_x==32 && s_gpu.clip_y==16 && s_gpu.clip_w==576 && s_gpu.clip_h==448 &&
        dma_resolve(s_gpu.color_offset)==forest.offset && surface_begin_batch((uint8_t*)xbox_GetMemoryOffset()))
        return 6;
#endif
    if (!forestOptions.screenPasses || projective || (!forest.ready && !battle_screen()) || !forest.active || s_gpu.idx_count!=4 ||
        !s_gpu.blend_enable || s_gpu.blend_sfactor!=NV097_BLEND_SRC_ALPHA ||
        s_gpu.blend_equation!=NV097_BLEND_FUNC_ADD || s_gpu.color_write_disabled ||
        surface_bpp()!=4 || s_gpu.depth_write || s_gpu.depth_func!=0x207 ||
        !s_gpu.combiner_ready || !nv2a_rc_is_double_modulate(&s_gpu.combiner) ||
        s_gpu.sample_mask!=1 || !t->valid || t->color!=0x1e ||
        t->addr_u!=3 || t->addr_v!=3 || t->pitch!=t->width*4) return 0;
    unsigned dst=dma_resolve(s_gpu.color_offset);
    int small=t->width==256 && t->height==256;
    if (!small && !(t->width==640 && t->height==480)) return 0;
    int main=dst==forest.offset;
    if (main) {
        if (s_gpu.pitch!=2560 || s_gpu.clip_x!=32 || s_gpu.clip_y!=16 ||
            s_gpu.clip_w!=576 || s_gpu.clip_h!=448 ||
            s_gpu.blend_dfactor!=(small ? NV097_BLEND_ONE : NV097_BLEND_ONE_MINUS_SRC_ALPHA)) return 0;
    } else if (small || t->offset!=forest.offset || s_gpu.pitch!=1024 ||
               s_gpu.clip_x || s_gpu.clip_y || s_gpu.clip_w!=256 || s_gpu.clip_h!=256 ||
               s_gpu.blend_dfactor!=NV097_BLEND_ONE) return 0;
    uint64_t srcEnd=(uint64_t)t->offset+t->height*t->pitch;
    uint64_t dstEnd=(uint64_t)dst+s_gpu.pitch*(main ? 464 : 256);
    uint64_t end=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    if (t->offset<XBOX_CONTIG_BASE || dst<XBOX_CONTIG_BASE || srcEnd>end || dstEnd>end ||
        (t->offset<dstEnd && dst<srcEnd) || !surface_begin_batch((uint8_t*)xbox_GetMemoryOffset())) return 0;
    // Non-overlapping color-only reductions. In-place consumers stay on CPU.
    if (!main) return forestOptions.downsample ? 3 : 0;
    return small ? 4 : 5;
}

static void screen_begin(unsigned mode) {
    const Texture *t=texture_stage(0);
    unsigned dst=dma_resolve(s_gpu.color_offset);
#if TA_CHAIN >= 2
    if (screen.dst==dst && forest.enabled && forest.batches &&
        ((mode==5 && screen.mode==4 && forest.batches==1 && forest.counts[0]==6) ||
         (mode==6 && screen.mode==5 && screen.chain && forest.batches==2 && forest.counts[1]==6))) {
        if (mode==5) {
            screen.pass[0]=forest.draw;
            screen.pass[1]=forest.draw;
            screen.pass[1].texture_width=640;
            screen.pass[1].texture_height=480;
            screen.pass[1].texture_bytes=640*480*4;
            memcpy(screen.largeCopy,(uint8_t*)xbox_GetMemoryOffset()+t->offset,sizeof(screen.largeCopy));
            screen.chain=1;
        }
        screen.mode=mode;
        screen.src=t->offset;
        forest.first=forest.draw.vertex_count;
        forest.collecting=1;
        forest.slots[forest.batches]=mode==5;
        return;
    }
#endif
    if (screen.mode!=mode || (mode!=6 && screen.src!=t->offset) || screen.dst!=dst || forest.batches>=8)
        forest_flush();
    if (!forest.batches) {
        if (forest.paired && mode==3)
            memcpy(screen.reference,s_surface,sizeof(screen.reference));
        screen.mode=mode;
        screen.src=t->offset;
        screen.dst=dst;
        screen_check=0;
#if defined(TA_BATTLE) && !defined(TA_BATTLE_SPEED)
        screen_check=mode!=6 && battle_screen() && forest.flips%13==0;
        if (screen_check) {
            unsigned width=mode==3 ? 256 : 608;
            for (unsigned y=0;y<(mode==3 ? 256 : 464);y++)
                memcpy(screen_input+y*width,s_surface+y*s_gpu.pitch,width*4);
        }
#endif
#if TA_CHAIN >= 2
        screen.chain=0;
        if(mode==4) {
            const void *src=forest.paired && t->offset==screen.small ?
                (const void*)screen.scratch[1] : (const uint8_t*)xbox_GetMemoryOffset()+t->offset;
            memcpy(screen.smallCopy,src,sizeof(screen.smallCopy));
        }
#endif
        unsigned w=mode==3 ? 256 : 608, h=mode==3 ? 256 : 464;
        forest.draw=(PgraphProjectiveDraw){w,h,s_gpu.clip_x,s_gpu.clip_y,w,h,t->width,t->height,
            1,0,0,3,3,7,0,7,0,0,t->pitch*t->height,0};
        if (mode==3 && !screen.small) {
            screen.small=dst;
            if (forest.paired) for (int i=0;i<2;++i)
                memcpy(screen.scratch[i],s_surface,sizeof(screen.scratch[i]));
        }
        if (forest.paired && mode==3) {
            if (screen.small!=dst) forest_fail("intermediate changed");
            memcpy(screen.hybridControl,screen.scratch[1],sizeof(screen.scratch[1]));
            memcpy(screen.source,(uint8_t*)xbox_GetMemoryOffset()+screen.src,sizeof(screen.source));
            for (unsigned y=16;y<464;++y)
                memcpy(screen.source+640*y+32,forest.shadow[1][0]+640*y+32,576*4);
        }
        if (forest.paired && mode==4 && screen.small==t->offset &&
            memcmp(screen.scratch[0],(uint8_t*)xbox_GetMemoryOffset()+screen.small,sizeof(screen.scratch[0])))
            forest_fail("intermediate control mismatch");
    }
    forest.horse=0;
    forest.first=forest.draw.vertex_count;
    forest.collecting=1;
    forest.slots[forest.batches]=0;
}

static void screen_publish(void) {
    const uint8_t *base=(const uint8_t*)xbox_GetMemoryOffset();
    const uint8_t *src=base+screen.src;
    unsigned w=forest.draw.width, h=forest.draw.height;
    uint8_t *dst=(uint8_t*)xbox_GetMemoryOffset()+screen.dst;
    unsigned pitch=w==256 ? 1024 : 2560;
    if (forest.paired) {
        if (screen.mode==3) {

            src=(uint8_t*)screen.source;
        } else if (screen.mode==4 && screen.src==screen.small) src=(uint8_t*)screen.scratch[1];
        dst=(uint8_t*)(w==256 ? screen.scratch[1] : forest.shadow[1][0]);
    }
    if (screen_check) memcpy(forest.planes[0],screen_input,w*h*4);
    else for (unsigned y=0;y<h;++y) memcpy(forest.planes[0]+y*w,dst+y*pitch,w*4);
    double us;
#if TA_CHAIN >= 2
    if (screen.chain) {
        const uint8_t *textures[2]={(const uint8_t*)screen.smallCopy,(const uint8_t*)screen.largeCopy};
        if (forest.paired) {
            memcpy(screen.split,forest.planes[0],sizeof(screen.split));
            unsigned first=0, zero=0;
            for (unsigned i=0;i<3 && i<forest.batches;i++) {
                PgraphProjectiveDraw pass=screen.pass[i==1];
                pass.vertex_count=i==2 ? forest.draw.vertex_count-first : forest.counts[i];
                if (forest_submit(&pass,forest.vertices+first,textures+(i==1),screen.split,NULL,
                    1,&zero,1,&pass.vertex_count,0,4+i,NULL,NULL,0,0)<0) forest_fail("split screen");
                first+=pass.vertex_count;
            }
        }
        us=forest_submit(&forest.draw,forest.vertices,textures,forest.planes[0],NULL,
            2,forest.slots,forest.batches,forest.counts,0,7,screen.pass,NULL,0,0);
        if (forest.paired && memcmp(screen.split,forest.planes[0],sizeof(screen.split)))
            forest_fail("screen chain mismatch");
        screen.merged+=1+(forest.batches>2);
    } else
#endif
    us=forest_submit(&forest.draw,forest.vertices,&src,forest.planes[0],NULL,
        1,forest.slots,forest.batches,forest.counts,0,screen.mode,NULL,NULL,0,0);
    if (us<0) forest_fail("screen submit");
#ifdef TA_BLEND_GPU
    if (forest.paired && screen.mode==6
#if TA_CHAIN >= 2
        && !screen.chain
#endif
    ) {
        for (unsigned y=0;y<464;y++)
            if (memcmp(forest.planes[0]+y*608,screen.flatControl+y*640,608*4))
                forest_fail("flat group mismatch");
    }
#endif
    if (forest.paired && screen.mode==3) {
        unsigned mismatch=0, upstream=0;
        for (unsigned i=0;i<256*256;++i) {
            mismatch+=screen.hybridControl[i]!=forest.planes[0][i];
            upstream+=screen.hybridControl[i]!=screen.scratch[0][i];
        }
        fprintf(stderr,"[combined] frame=%u passes=%u mismatch=%u upstream=%u\n",
                forest.sample+1,forest.batches,mismatch,upstream);
        if (mismatch) forest_fail("combined reduction differs from software");
    }
    forest.gpu_us+=us;
    if (screen_check) {
        unsigned changed=0, beyond=0, peak=0;
        for(unsigned y=0;y<h;y++) for(unsigned x=0;x<w;x++){
            uint32_t a=forest.planes[0][y*w+x], b=((uint32_t*)(dst+y*pitch))[x];
            unsigned delta=0;
            for(int k=0;k<32;k+=8) {
                unsigned d=abs((int)((a>>k)&255)-(int)((b>>k)&255));
                if (d>delta) delta=d;
            }
            changed+=delta!=0; beyond+=delta>2; if(delta>peak) peak=delta;
        }
        fprintf(stderr,"[screen-check] flip=%u mode=%u chain=%u changed=%u beyond2=%u peak=%u\n",
            forest.flips,screen.mode,
#if TA_CHAIN >= 2
            screen.chain,
#else
            0,
#endif
            changed,beyond,peak);
        screen_check=0;
        return;
    }
    for (unsigned y=0;y<h;++y) memcpy(dst+y*pitch,forest.planes[0]+y*w,w*4);
    if (!forest.paired) {
        s_gpu.tris_drawn+=forest.draw.vertex_count/3;
        s_gpu.drawn_offset=s_gpu.color_offset;
        s_gpu.drawn_pitch=s_gpu.pitch;
    }
}

// An unsupported blend may clip away entirely. Publish before its first
// software triangle, even when that triangle later fails depth or alpha.
static void forest_before_triangle(void) {
    if (!forest.collecting && forest.batches) forest_flush();
}

#include "depth_mask.h"
#if TA_CHAIN
static void forest_vertex_barrier(void) {
    if (!forest.batches || s_gpu.inline_active || !s_gpu.idx_count) return;
    uint64_t last=0;
    for (unsigned i=0;i<s_gpu.idx_count;i++) if (last<s_gpu.idx[i]) last=s_gpu.idx[i];
    const uint64_t color=screen.mode ? screen.dst : forest.offset;
    const uint64_t span=screen.mode==3 ? 256*1024 : 464*2560;
    const uint64_t z=(uintptr_t)forest.zeta-(uintptr_t)xbox_GetMemoryOffset();
    for (unsigned i=0;i<NV_VERTEX_ATTRS;i++) {
        const VertexAttr *a=&s_gpu.attr[i];
        if (!a->size || !a->stride || !a->offset) continue;
        uint64_t end=a->offset+last*a->stride+16;
        if ((a->offset<color+span && end>color) ||
            (!screen.mode && a->offset<z+464*2560 && end>z)) {
            ++forest.aliases;
            forest_flush();
            break;
        }
    }
}
#endif

#ifdef TA_BATTLE
#include "battle_check.h"
#endif
#ifdef TA_COMBAT_EFFECTS
#include "color_only.h"
#endif
#ifdef THIRDAGE_STANDARD_RENDERER
// Recognize the captured outpost terrain strip independently of the
// opening horse. A direct load skips it and New Game sets forest.sample.
static int outpost_terrain(int projective, const Texture *t)
{
    if (s_gpu.idx_count!=942 || projective!=1 || s_gpu.transform_mode!=4 ||
        s_gpu.inline_active || s_gpu.prim!=NV_PRIM_TRIANGLE_STRIP ||
        !t->valid || t->format_word!=0x08810c29 || t->filter!=0x02062000 ||
        t->control!=0x4003ffc0 || t->width!=256 || t->height!=256 ||
        t->addr_u!=1 || t->addr_v!=1 || s_gpu.sample_mask!=1 ||
        !s_gpu.combiner_ready || !nv2a_rc_is_double_modulate(&s_gpu.combiner) ||
        s_gpu.color_write_disabled || !s_gpu.depth_enabled || !s_gpu.depth_write ||
        s_gpu.depth_func!=0x206 || s_gpu.depth_clamp || s_gpu.stencil_enabled ||
        !s_gpu.alpha_enabled || s_gpu.alpha_func!=0x204 || s_gpu.alpha_ref ||
        !s_gpu.blend_enable || s_gpu.blend_equation!=NV097_BLEND_FUNC_ADD ||
        s_gpu.blend_sfactor!=NV097_BLEND_SRC_ALPHA ||
        s_gpu.blend_dfactor!=NV097_BLEND_ONE_MINUS_SRC_ALPHA ||
        s_gpu.shade_mode!=0x1d01 || s_gpu.clip_x!=32 || s_gpu.clip_y!=16 ||
        s_gpu.clip_w!=576 || s_gpu.clip_h!=448 || s_gpu.pitch!=2560 ||
        s_gpu.zeta_pitch!=2560 || (s_gpu.format&0xfffu)!=0x128) return 0;

    const char *filter=FOREST_OPTION(RECOMP_NV2A_BC1_FILTER);
    const char *diffuse=getenv("RECOMP_NV2A_PROJECTIVE_DIFFUSE");
    const char *alpha=getenv("RECOMP_NV2A_PROJECTIVE_ALPHA");
    const char *uv=getenv("RECOMP_NV2A_SIGNED_UV");
    if (!filter || strcmp(filter,"1") || !diffuse || strcmp(diffuse,"1") ||
        !alpha || strcmp(alpha,"1") || !uv || strcmp(uv,"1")) return 0;
    uint64_t signature=UINT64_C(14695981039346656037);
    for (unsigned i=0;i<s_gpu.idx_count;i++)
        signature=(signature^s_gpu.idx[i])*UINT64_C(1099511628211);
#if defined(TA_TEST_WARP) && defined(TA_TEST_OUTPOST_SIGNATURE)
    // Exercise the full matcher with a synthetic strip in the standalone test.
    return signature==TA_TEST_OUTPOST_SIGNATURE;
#else
    return signature==UINT64_C(0xd0b407817a3f8a03);
#endif
}
#endif

static int openingForest, sawProjective;
static void forest_begin(int projective, uint8_t *zeta) {
    if (!FOREST_OPTION(TA_FOREST_DIR)) return;
#ifdef TA_COMBAT_EFFECTS
    if (fx_begin(projective,zeta)) return;
#endif
    unsigned mode=screen_mode(projective);
    if (mode) {
        screen_begin(mode);
#ifdef TA_BLEND_GPU
        if (mode==6) {
            overlay_snapshot(0);
            if (forest.paired && !forest.batches)
                for(unsigned y=0;y<464;y++)
                    memcpy(screen.flatControl+640*y,forest.shadow[1][0]+640*y,608*4);
        }
#endif
        return;
    }
    if (screen.mode) forest_flush();
    if (!projective || !zeta) { forest_flush(); return; }
    uint64_t hash = UINT64_C(14695981039346656037);
    for (unsigned i=0;s_gpu.idx_count==2838 && i<s_gpu.idx_count;++i)
        hash=(hash^s_gpu.idx[i])*UINT64_C(1099511628211);
    forest.horse=hash==UINT64_C(0x43422a05deb21cc6);
    const Texture *t=texture_stage(0);
    const uint32_t available=xbox_ContiguousAllocatedBytes();
    const uint32_t offset=t->offset-XBOX_CONTIG_BASE;
    unsigned size=t->width, bytes=size*size/2;
    // The first forest terrain precedes the horse that normally identifies
    // the scene. Recognize its index stream only for this flip. Leave the
    // actual sample counter and per-material validation unchanged.
    if (!forest.sample && !sawProjective && !forest.paired && !FOREST_OPTION(TA_PAIR) &&
        s_gpu.idx_count==24 && t->format_word==0x08810c29 && t->filter==0x02062000 &&
        t->width==256 && t->height==256 && s_gpu.depth_func==0x206 &&
        s_gpu.sample_mask==1 && s_gpu.alpha_enabled && !s_gpu.depth_clamp &&
        s_gpu.combiner_ready && nv2a_rc_is_double_modulate(&s_gpu.combiner)) {
        uint64_t signature=UINT64_C(14695981039346656037);
        for (unsigned i=0;i<24;i++)
            signature=(signature^s_gpu.idx[i])*UINT64_C(1099511628211);
        openingForest=signature==UINT64_C(0x4d6366cf7d8aa54d);
    }
    int enteringOutpost=0;
#ifdef THIRDAGE_STANDARD_RENDERER
    // Earlier draws in this flip may belong to another pass. A miss must
    // neither rule out a later match nor clear a previous one.
    if (!forest.outpost && !forest.paired && !FOREST_OPTION(TA_PAIR))
        enteringOutpost=outpost_terrain(projective,t);
#endif
    sawProjective=1;
    const int sceneKnown=forest.sample || forest.outpost || enteringOutpost || openingForest;
    unsigned levels=(t->format_word>>16)&15;
    // The software path point samples DXT3 even with a linear BC1 filter word.
    unsigned blend=0;
    int overlay=0;
#ifdef TA_BLEND_GPU
    overlay=forest.active && forest.enabled && s_gpu.idx_count==4096 &&
        t->format_word==0x07740e29 && t->filter==0x02062000 && size==128 &&
        t->color==0xe && s_gpu.depth_write && s_gpu.alpha_enabled && s_gpu.alpha_func==0x204 &&
        !s_gpu.alpha_ref && s_gpu.blend_enable && !s_gpu.depth_clamp;
    if (overlay) { blend=2; levels=1; } // Original BC2 sampler uses level zero.
#endif
    int extra=0, additiveDepth=0, attack=0, bcParticle=0;
    int clampedMist=0, combatBurst=0, rewardClamp=0;
#ifdef TA_BATTLE
    additiveDepth=sceneKnown && !forest.horse && !forest.paired &&
        t->format_word==0x05510e29 && (t->filter==0x02062000
#ifdef TA_COMBAT_EFFECTS
        || (t->filter==0x02063f24 && t->control==0x4003ffc0)
#endif
        ) &&
        size==32 && t->height==32 && t->color==0xe &&
        s_gpu.blend_enable && s_gpu.blend_dfactor==1 && !s_gpu.depth_write &&
        !s_gpu.alpha_enabled && !s_gpu.depth_clamp;
#ifdef TA_COMBAT_EFFECTS
    // The 32-square glow appears in exploration and at battle entry.
    // The scalar BC2 sampler always reads level zero. Only ignore the low
    // bias bits on that wrapped texture. Keep the clamped mist exact.
    if (sceneKnown && !forest.horse && !forest.paired && projective==2 && s_gpu.prim==NV_PRIM_QUADS &&
        t->color==0xe && t->control==0x4003ffc0 &&
        t->height==size && !s_gpu.depth_clamp && !s_gpu.depth_write &&
        !s_gpu.alpha_enabled && s_gpu.depth_func==0x206 && s_gpu.blend_enable &&
        s_gpu.blend_dfactor==NV097_BLEND_ONE) {
        clampedMist=forest.outpost && t->format_word==0x07710e29 && size==128 && t->addr_u==3 && t->addr_v==3 &&
                    t->filter==0x02063f4b;
        const int wrappedGlow=t->format_word==0x05510e29 && size==32 && t->addr_u==1 && t->addr_v==1 &&
                              (t->filter&0xfffff000u)==0x02063000u;
        if (clampedMist || wrappedGlow) additiveDepth=1;
    }
#endif
    if (additiveDepth) { extra=3; blend=2; }
#ifdef TA_FOREST_EE
    // Only the observed Eregion double-modulate BC2 profile. Depth GEQUAL
    // remains enabled. No depth writes, no alpha test, point sampling.
    // Single-level BC2 uses level zero in both paths. The low 12 bits
    // vary with LOD bias. Keep the filter mode and addressing fixed.
    if(sceneKnown && !forest.horse && !forest.paired &&
       ((t->format_word==0x07710e29 && size==128) ||
        (t->format_word==0x06610e29 && size==64)) && t->height==size &&
       (t->filter & 0xfffff000u)==0x02063000 && t->control==0x4003ffc0 &&
       t->addr_u==1 && t->addr_v==1 && !s_gpu.depth_clamp &&
       !s_gpu.depth_write && s_gpu.depth_func==0x206 && !s_gpu.alpha_enabled &&
       s_gpu.blend_enable && nv2a_rc_is_double_modulate(&s_gpu.combiner)){
        extra=12; blend=2;
        additiveDepth=s_gpu.blend_dfactor==NV097_BLEND_ONE;
    }
#endif
    // DXT3 particle quads with ALWAYS and a read-only z target.
    // Opening forest particles follow the horse draw, including sample zero.
    // Reuse the ALWAYS, read-only additive pipeline for this exact state.
    int openingParticle=forest.ready && !forest.horse && !forest.paired &&
        t->format_word==0x07710e29 && t->filter==0x02063f2e &&
        size==128 && t->height==128 && t->addr_u==1 && t->addr_v==1 &&
        s_gpu.blend_dfactor==NV097_BLEND_ONE;
    attack=(openingParticle || (sceneKnown && !forest.paired && !forest.horse && !forest.ready)) &&
        s_gpu.depth_func==0x207 && !s_gpu.depth_write && !s_gpu.depth_clamp &&
        !s_gpu.alpha_enabled && s_gpu.blend_enable && t->color==0xe &&
        (size==32 || size==64 || size==128) && t->height==size && levels==1 &&
        (t->filter&0x0fff0000)==0x02060000 && t->addr_u==t->addr_v &&
        (t->addr_u==1 || t->addr_u==3);
    if (attack) {
        additiveDepth=s_gpu.blend_dfactor==NV097_BLEND_ONE;
        extra=additiveDepth ? 6 : 7;
#ifdef TA_COMBAT_EFFECTS
        // The inline combat burst sets REVERSE_SUBTRACT. For SRC_ALPHA/ONE
        // blend_argb still does a saturating add. Preserve that result in
        // the ordered BC2 compute pass, with ALWAYS on this material.
        // Only LOD bias changes across the burst. BC2 reads level zero.
        combatBurst=additiveDepth && s_gpu.blend_equation==0x800b &&
            s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA && !s_gpu.stencil_enabled &&
            projective==2 && s_gpu.transform_mode==6 && s_gpu.inline_active &&
            s_gpu.prim==NV_PRIM_QUADS && s_gpu.idx_count==128 &&
            t->format_word==0x06610e29 && size==64 && t->addr_u==1 &&
            t->control==0x4003ffc0 && (t->filter&0xfffff000u)==0x02063000u;
        if (combatBurst) extra=3;
#endif
#ifdef TA_SYNC_CHAINS
        // This exact read-only BC2 draw sits between GEQUAL particle
        // groups. Carry ALWAYS on the material, not on the entire batch.
        if(openingParticle && additiveDepth && t->control==0x4003ffc0)
            extra=12;
#endif
        blend=2;
    }
#ifdef TA_COMBAT_EFFECTS
    // Two rectangular BC2 layers in the outpost level-up animation share
    // ordered additive blending. The tall one ignores Z, the short one
    // tests GEQUAL. Carry the test and the address mode on each material.
    if (forest.outpost && !forest.horse && !forest.ready && !forest.paired &&
        projective==2 && s_gpu.transform_mode==6 && s_gpu.inline_active &&
        s_gpu.prim==NV_PRIM_QUADS && !s_gpu.stencil_enabled && !s_gpu.depth_clamp &&
        !s_gpu.depth_write && !s_gpu.alpha_enabled && s_gpu.blend_enable &&
        s_gpu.blend_dfactor==NV097_BLEND_ONE && t->color==0xe &&
        t->filter==0x02063f3c && t->control==0x4003ffc0) {
        rewardClamp=s_gpu.depth_func==0x206 && (s_gpu.idx_count==112 || s_gpu.idx_count==144) &&
            t->format_word==0x05610e29 && size==64 && t->height==32 && t->addr_u==3 && t->addr_v==3;
        const int rewardWrap=s_gpu.depth_func==0x207 &&
            (s_gpu.idx_count==8 || s_gpu.idx_count==16 || s_gpu.idx_count==24) &&
            t->format_word==0x08710e29 && size==128 && t->height==256 && t->addr_u==1 && t->addr_v==1;
        if (rewardClamp || rewardWrap) {
            attack=rewardWrap;
            extra=3; blend=2; additiveDepth=1;
        }
    }
#endif
    if (sceneKnown && !forest.horse && !forest.paired &&
        t->format_word==0x08840c29 && (t->filter==0x02062000 ||
            (forest.outpost && projective==2 && t->filter==0x02063f09 && t->control==0x4003ffc0)) &&
        size==256 && t->height==256 && !s_gpu.blend_enable && !s_gpu.depth_clamp)
        extra=1;
    // Four-level BC1 in the forest behind rewards and near the doors.
    // Opaque 64-square and 512x256 strips otherwise split the adjacent GPU
    // batches at each software draw. Retain the usual alpha and depth guards.
    const int rewardTerrain=!s_gpu.blend_enable && !forest.paired && !forest.ready &&
        ((size==64 && t->height==64 && t->format_word==0x06640c29) ||
         (size==512 && t->height==256 && t->format_word==0x08940c29));
    if (forest.outpost && !forest.horse && projective==1 &&
        (rewardTerrain || (t->height==64 &&
            ((size==256 && t->format_word==0x06840c29) ||
             (size==128 && t->format_word==0x06740c29)))) &&
        t->filter==0x02062000 && t->control==0x4003ffc0 && !s_gpu.depth_clamp &&
        s_gpu.depth_write && !s_gpu.stencil_enabled && FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)) {
        extra=s_gpu.blend_enable ? 4 : 1;
        blend=s_gpu.blend_enable ? 1 : 0;
        bytes=size*t->height/2;
    }
    if (sceneKnown && !forest.horse && !forest.paired && levels==1 &&
        !s_gpu.depth_clamp && (t->filter&0x0fff0000)==0x02060000 &&
        (size==128 || size==256) && (t->height==size || t->height==size/2)) {
        if(t->color==0xc && !s_gpu.blend_enable && (size==128 || size!=t->height)) {
            extra=1; bytes=size*t->height/2;
        }
        if(t->color==0xe && s_gpu.blend_enable && s_gpu.depth_write &&
           s_gpu.alpha_enabled && s_gpu.alpha_func==0x204 && !s_gpu.alpha_ref) {
            extra=2; blend=2;
        }
    }
#endif
    if (s_gpu.blend_enable) {
#ifdef TA_BATTLE
        if (sceneKnown && !forest.paired && !forest.horse && t->color==0xc &&
            (size==128 || size==256) && (levels==1 || levels==4) &&
            (t->height==size || t->height==size/2) &&
            (t->filter&0x0fff0000)==0x02060000 && !s_gpu.depth_clamp) {
            extra=4; blend=1; bytes=size*t->height/2;
        }
#endif
        if (t->color==0xe && size==64 && levels==1 && !s_gpu.depth_write && !s_gpu.alpha_enabled)
            blend=2;
        if (t->color==0xc && size==256) blend=1;
#ifdef TA_CAMERA_BLEND
        if(sceneKnown && !forest.horse && !forest.paired && !s_gpu.depth_clamp){
            if(camera_profile(t)) blend=1;
            if(t->filter==0x02062000 && ((t->format_word==0x06640c29 && size==64 && t->height==64) ||
               (t->format_word==0x08940c29 && size==512 && t->height==256))){
                extra=4; blend=1; bytes=size*t->height/2;
            }
        }
#endif
#ifdef TA_BATTLE
        if(extra==4 && levels==1 && !forest.ready && !s_gpu.depth_write &&
           s_gpu.depth_func==0x207 && s_gpu.blend_dfactor==NV097_BLEND_ONE &&
           FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)) {
#ifdef TA_COMBAT_EFFECTS
            // Additive BC1 leaf overlay uses wrap, not the 256-square clamp profile.
            if(t->format_word==0x07710c29 && size==128 && t->height==128 &&
               t->control==0x4003ffc0 && t->addr_u==1 && t->addr_v==1 &&
               !s_gpu.alpha_enabled && s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA)
                bcParticle=8;
#endif
            if(t->format_word==0x08810c29 && size==256 && t->height==256 &&
               t->addr_u==3 && t->addr_v==3 && !s_gpu.alpha_enabled &&
               s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA) bcParticle=8;
            if(t->format_word==0x07710c29 && size==128 && t->height==128 &&
               t->addr_u==1 && t->addr_v==1 && s_gpu.alpha_enabled &&
               s_gpu.alpha_func==0x204 && !s_gpu.alpha_ref && s_gpu.blend_constant_alpha &&
               s_gpu.blend_sfactor==NV097_BLEND_CONSTANT_ALPHA) bcParticle=9;
            if(bcParticle) {
                extra=bcParticle; additiveDepth=attack=1;
                blend=2; // isolate from depth-writing draws
            }
        }
#endif
#ifdef TA_COMBAT_EFFECTS
        if(sceneKnown && !forest.paired && !forest.horse && !forest.ready &&
           levels==1 && !s_gpu.depth_write && !s_gpu.depth_clamp && !s_gpu.alpha_enabled &&
           (s_gpu.depth_func==0x206 || s_gpu.depth_func==0x207) &&
           s_gpu.blend_dfactor==NV097_BLEND_ONE &&
           ((t->addr_u==1 && t->addr_v==1) ||
            (size==64 && t->addr_u==3 && t->addr_v==3 && s_gpu.depth_func==0x206)) &&
           t->height==size && t->control==0x4003ffc0 && (t->filter&0xfffff000u)==0x02063000 &&
           ((size==64 && t->format_word==0x06610c29) ||
            (size==128 && t->format_word==0x07710c29) ||
            (size==256 && t->format_word==0x08810c29)) && FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)){
            extra=bcParticle=15; blend=2; additiveDepth=1; attack=s_gpu.depth_func==0x207;
            bytes=size*size/2;
        }
        if(sceneKnown && !forest.paired && !forest.horse && !forest.ready &&
           levels==1 && s_gpu.depth_write && !s_gpu.depth_clamp && s_gpu.depth_func==0x206 &&
           s_gpu.alpha_enabled && s_gpu.alpha_func==0x204 && !s_gpu.alpha_ref &&
           s_gpu.blend_sfactor==NV097_BLEND_CONSTANT_ALPHA && !s_gpu.blend_constant_alpha &&
           s_gpu.blend_dfactor==0x8004 && t->control==0x4003ffc0 &&
           t->addr_u==1 && t->addr_v==1 && t->filter==0x02063f09 &&
           ((t->format_word==0x06710c29 && size==128 && t->height==64) ||
            (t->format_word==0x07710c29 && size==128 && t->height==128) ||
            (t->format_word==0x07810c29 && size==256 && t->height==128) ||
            (t->format_word==0x08810c29 && size==256 && t->height==256)) &&
           FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)){
            extra=18; blend=1; bytes=size*t->height/2;
        }
        // Preserve the existing software configuration when constant
        // alpha is unavailable: accepted pixels replace the destination.
        if(sceneKnown && !forest.paired && !forest.horse && !forest.ready &&
           levels==1 && !s_gpu.depth_write && !s_gpu.depth_clamp &&
           s_gpu.depth_func==0x207 && s_gpu.blend_dfactor==NV097_BLEND_ONE &&
           s_gpu.blend_sfactor==NV097_BLEND_CONSTANT_ALPHA && !s_gpu.blend_constant_alpha &&
           t->format_word==0x07710c29 && t->filter==0x02062000 && t->control==0x4003ffc0 &&
           size==128 && t->height==128 && t->addr_u==1 && t->addr_v==1 &&
           s_gpu.alpha_enabled && s_gpu.alpha_func==0x204 && !s_gpu.alpha_ref &&
           FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)){
            extra=bcParticle=17; blend=2; additiveDepth=attack=1;
        }
        // These overlays double RGB only. Alpha is texture times diffuse.
        const Nv2aCombiner *rc=&s_gpu.combiner;
        if(sceneKnown && !forest.paired && !forest.horse && !forest.ready &&
           levels==1 && !s_gpu.depth_write && !s_gpu.depth_clamp &&
           s_gpu.depth_func==0x207 && s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA &&
           t->control==0x4003ffc0 && (t->filter&0xfffff000u)==0x02063000 &&
           rc->configured && rc->shader==1 && rc->control==1 &&
           rc->rgb_in[0]==0x08040000 && rc->rgb_out[0]==0x10c00 &&
           rc->alpha_in[0]==0x18140000 && rc->alpha_out[0]==0xc00 &&
           rc->final[0]==12 && rc->final[1]==0x1c80) {
            if(t->format_word==0x05510c29 && size==32 && t->height==32 &&
               t->addr_u==3 && t->addr_v==3 && (!s_gpu.alpha_enabled ||
               (s_gpu.alpha_func==0x206 && s_gpu.alpha_ref==2)) &&
               FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)){
                extra=bcParticle=13; attack=1; blend=2;
            }
            if(s_gpu.idx_count==4 && s_gpu.transform_mode==6 &&
               ((!s_gpu.alpha_enabled) || (s_gpu.alpha_func==0x206 && s_gpu.alpha_ref==2)) &&
               t->addr_u==t->addr_v &&
               ((t->format_word==0x04410e29 && size==16 && t->height==16 && t->addr_u==3) ||
                (t->format_word==0x05510e29 && size==32 && t->height==32 && t->addr_u==1) ||
                (t->format_word==0x04510e29 && size==32 && t->height==16 && t->addr_u==3) ||
                (t->format_word==0x05410e29 && size==16 && t->height==32 && t->addr_u==1))){
                extra=16; attack=1; blend=2;
            }
            if(t->format_word==0x06710e29 && size==128 && t->height==64 &&
               t->addr_u==1 && t->addr_v==1 && s_gpu.alpha_enabled &&
               s_gpu.alpha_func==0x206 && s_gpu.alpha_ref==2){
                extra=14; attack=1; blend=2;
            }
        }
#endif
        if (!blend || (extra!=18 && bcParticle!=9 && bcParticle!=17 && s_gpu.blend_sfactor!=NV097_BLEND_SRC_ALPHA) ||
            (extra!=18 && !additiveDepth && s_gpu.blend_dfactor!=NV097_BLEND_ONE_MINUS_SRC_ALPHA) ||
            (s_gpu.blend_equation!=NV097_BLEND_FUNC_ADD && !combatBurst)) {
            if (forest.batches && (forest.zeta!=zeta || forest.offset!=dma_resolve(s_gpu.color_offset) ||
                s_gpu.pitch!=2560 || s_gpu.zeta_pitch!=2560)) forest_flush();
            return;
        }
    }
    int bc3=forestOptions.dxt5 && t->color==0x0f && size==128 && t->height==64 && levels==4 && !s_gpu.blend_enable;
#ifdef TA_BATTLE
    if (sceneKnown && !forest.paired && !forest.horse && forestOptions.dxt5 &&
        t->color==0xf && !s_gpu.blend_enable && !s_gpu.depth_clamp &&
        (levels==1 || levels==4) && (size==128 || size==256) &&
        (t->height==size || t->height==size/2) && !bc3) {
        bc3=1; extra=5;
    }
#endif
#ifdef TA_CAMERA_BLEND
    unsigned camera=sceneKnown && !forest.horse && !forest.paired ? camera_profile(t) : 0;
    if(camera){
        extra=camera; blend=1;
        bytes=camera==10 ? 16384 : 32768;
    }
#endif
    int mip=!bc3 && (size==128 || blend==1 || extra==1) && levels==4 && (t->filter&0x0fff0000)==0x02060000 &&
            FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)!=NULL;
    unsigned last=(t->control>>6)&4095, first=(t->control>>18)&4095;
    last=mip && last ? (last<3 ? last : 3) : 0;
    if (first>last) first=last;
    float bias=mip ? nv2a_bc1_lod_bias(t->filter) : 0;
    if (mip) bytes+=bytes/4+bytes/16+bytes/64;
    if (blend==2 && !bcParticle) bytes=size*t->height;
    // DXT5 has 16 bytes per 4x4 block. All four extents are block aligned.
    if (bc3) { bytes=size*t->height;
        if (levels==4) bytes+=bytes/4+bytes/16+bytes/64; first=last=0; }
    if ((!forest.horse && ((!sceneKnown && !attack) || (!blend && forest.ready) || (!blend && !mip && !bc3 && !extra && size!=256 && size!=512))) ||
        (!bc3 && !extra && t->height!=size) || (forest.horse && size!=128) ||
        s_gpu.clip_x!=32 || s_gpu.clip_y!=16 || s_gpu.clip_w!=576 || s_gpu.clip_h!=448 ||
        s_gpu.pitch<608*4 || s_gpu.zeta_pitch<608*4 || surface_bpp()!=4 ||
        s_gpu.color_write_disabled || (!attack && s_gpu.depth_func!=0x206) ||
        (blend!=2 && (!s_gpu.depth_write || !s_gpu.alpha_enabled || s_gpu.alpha_func!=0x204 || s_gpu.alpha_ref)) ||
        s_gpu.sample_mask!=1 || !s_gpu.combiner_ready ||
#ifdef TA_CAMERA_BLEND
        (!camera && extra!=13 && extra!=14 && extra!=16 && !nv2a_rc_is_double_modulate(&s_gpu.combiner)) || !t->valid ||
        (!camera && blend!=2 && !bc3 && t->color!=0x0c) ||
#else
        !nv2a_rc_is_double_modulate(&s_gpu.combiner) || !t->valid || (blend!=2 && !bc3 && t->color!=0x0c) ||
#endif
        (!mip && !bc3 && levels!=1) || (t->format_word&0xf4)!=0x20 ||
        (!attack && !clampedMist && !rewardClamp && extra!=15 && (t->addr_u!=1 || t->addr_v!=1)) ||
        offset>=available || available-offset<bytes ||
        (s_gpu.depth_range_written&1 && s_gpu.depth_min!=0) ||
        (s_gpu.depth_range_written&2 && s_gpu.depth_max!=16777215.0f) ||
        s_gpu.pitch!=2560 || s_gpu.zeta_pitch!=2560 ||
        !surface_begin_batch((uint8_t*)xbox_GetMemoryOffset())) { forest_flush(); return; }
    // Only admit the outpost materials after the terrain draw passes the
    // normal surface and texture bounds checks. Publish its prefix first.
    if (enteringOutpost) {
        if (forest.batches) forest_flush();
        forest.outpost=1;
    }
    unsigned linear=!bc3 && (bcParticle || blend!=2) && (t->filter&0x0fff0000)==0x02060000 && FOREST_OPTION(RECOMP_NV2A_BC1_FILTER)!=NULL;
#ifdef TA_BATTLE
#ifdef TA_EE_MATERIALS
    // The admitted 64-square BC2 alpha pass uses the same read-only
    // GEQUAL pipeline as kind 12. Give it the normal alpha material tag
    // so an intervening additive draw cannot leak its destination factor.
    // Only the kind boundary changes. Keep the alias, capacity, target,
    // software fallback and semaphore flushes below and in the kernel.
    if(forest.batches && battle_kind==12 && !forest.draw.depth_write &&
       !extra && !overlay && !attack && !additiveDepth && blend==2 &&
       sceneKnown && !forest.horse && !forest.paired && !forest.ready &&
       t->format_word==0x06610e29 && size==64 && t->height==64 &&
       !s_gpu.depth_clamp && !s_gpu.depth_write && !s_gpu.alpha_enabled &&
       s_gpu.depth_func==0x206 && s_gpu.blend_enable &&
       s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA &&
       s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA)
        extra=12;
#endif
    // Depth-writing BC2 can share the ordered opaque upload. Never
    // combine it with a read-only group or an isolated accuracy sample.
    if (forest.batches && extra==9 && particle_factor!=(s_gpu.blend_color>>24)) forest_flush();
    int mergedBC2=forest.batches && forest.draw.depth_write && forest.blend!=2 &&
        !forest.ready && !forest.paired && extra==2;
#ifndef TA_BATTLE_SPEED
    if (!(forest.flips%97)) mergedBC2=0;
#endif
#ifdef TA_CAMERA_BLEND
#ifdef TA_COMBAT_EFFECTS
    // A depth-writing camera dispatch cannot include ordinary graphics draws.
    if(forest.batches && (((battle_kind==10 || battle_kind==11)!=(camera!=0)) ||
                          ((battle_kind==18)!=(extra==18)))){
        forest_flush(); mergedBC2=0;
    }
#endif
    if(camera==10){
        uintptr_t p=(uintptr_t)camera_palette(t),c=(uintptr_t)s_surface,z=(uintptr_t)zeta;
        if((p<c+464*2560 && p+1024>c) || (p<z+464*2560 && p+1024>z)){
            forest_flush();return;
        }
        linear=0;
    }
#if !defined(TA_VERIFY_BLEND) && !defined(TA_CAMERA_P8_ONLY)
    // Both camera materials have ordinary depth-write and SRC_ALPHA PSOs.
    // Only the pixel operation changes. Preserve other isolation rules.
    if(!(forest.batches && forest.draw.depth_write && forest.blend!=2 && blend!=2 &&
         (camera || battle_kind>=10) && (extra<2 || extra==4 || extra>=10) &&
         (battle_kind<2 || battle_kind==4 || battle_kind>=10)))
#endif
#endif
    if (forest.batches && !mergedBC2 && battle_kind!=extra &&
#ifdef TA_COMBAT_EFFECTS
        !((battle_kind==10 || battle_kind==11) && camera) &&
        !((battle_kind==13 || battle_kind==14 || battle_kind==16) &&
          (extra==13 || extra==14 || extra==16)) &&
#endif
        (battle_kind>=6 || extra>=6 || battle_kind==2 || battle_kind==3 || extra==2 || extra==3 || forest.flips%97==0)) forest_flush();
#endif
    int join=0;
#if TA_CHAIN > 0
    // Keep the original material boundary. Crossing it changed a color
    // pixel during split verification. Only append a depth-writing BC2 batch.
    join=forest.enabled && forest.active && !forest.ready && forest.draw.depth_write &&
         forest.blend!=2 && overlay;
#endif
#ifdef TA_BATTLE
    if (mergedBC2) join=1;
#endif
    if (forest.batches && ((!join && (overlay || (forest.blend==2)!=(blend==2))) || forest.horse ||
        // Do not defer a texture read overlapping pending color or depth.
        ((uint64_t)t->offset < (uint64_t)forest.offset+464*2560 &&
         (uint64_t)t->offset+bytes > forest.offset) ||
        ((uintptr_t)xbox_GetMemoryOffset()+t->offset < (uintptr_t)zeta+464*2560 &&
         (uintptr_t)xbox_GetMemoryOffset()+t->offset+bytes > (uintptr_t)zeta) ||
        forest.batches>=(
#if defined(TA_BATTLE) && !defined(TA_NARROW_BATCHES)
            !forest.paired && forest.draw.depth_write && forest.blend!=2 ?
            sizeof(forest.slots)/sizeof(forest.slots[0]) :
#endif
            512) || forest.materials>=(
#ifdef TA_BATTLE
        !forest.paired && forest.flips%97 ? (join?24:23) :
#endif
        (join?9:8)) || forest.draw.vertex_count>(join?30000:25000) ||
        forest.offset!=dma_resolve(s_gpu.color_offset) || forest.zeta!=zeta)) forest_flush();
    forest.enabled=FOREST_OPTION(TA_D3D12)!=NULL;
    forest.paired=FOREST_OPTION(TA_PAIR)!=NULL;
    PgraphProjectiveDraw spec={608,464,32,16,608,464,size,t->height,levels,first,last,t->addr_u,t->addr_v,attack ? 7 : 6,
        blend!=2 || overlay || extra==2,blend==2 && !overlay && extra!=2 && extra!=9 ? 7 : 4,0,0,bytes,linear};
#ifdef TA_CAMERA_BLEND
#ifdef TA_FOREST_EE
#ifdef TA_COMBAT_EFFECTS
    if(extra==16 || extra==13){
        spec.alpha_ref=s_gpu.alpha_enabled?1282u:1280u;
        spec.alpha_func=s_gpu.alpha_enabled?6:7;
    }
    if(extra==14){
        spec.alpha_ref=1280u+(extra==14 ? 2u : 0u);
        spec.alpha_func=extra==14 ? 6 : 7;
    }
#endif
    if(extra==12){
        // Private material tags, never guest alpha references.
        spec.alpha_ref=additiveDepth ? 768 : 1024;
        static unsigned eeDraws,eeJoined;
        eeJoined+=forest.batches!=0;
        if(++eeDraws%512==1)
            fprintf(stderr,"[forest-ee] %u draws=%u joined=%u\n",forest.flips,eeDraws,eeJoined);
    }
#endif
    if(camera){
        spec.alpha_ref=camera==10 ? 256 : 512;
        if(camera==10) spec.texture_bytes=65536;
        static unsigned hits[2];
        unsigned n=++hits[camera-10];
        if(n==1 || n%500==0) fprintf(stderr,"[camera] flip=%u kind=%u draws=%u\n",forest.flips,camera,n);
    }
#endif
    if (!forest.batches) {
        forest.splitCount=0;
        forest.blendMask=forest.bc3Mask=0;
        forest.draw=spec;
        forest.blend=blend;
        forest.bias=bias;
        forest.draw.filter_linear=linear;
        if (forest.paired && !forest.active) {
            for (unsigned y=0;y<464;++y) for (int i=0;i<2;++i) {
                memcpy(forest.shadow[i][0]+640*y,s_surface+y*2560,608*4);
                memcpy(forest.shadow[i][1]+640*y,zeta+y*2560,608*4);
            }
        } else if (forest.paired && (forest.offset!=dma_resolve(s_gpu.color_offset) || forest.zeta!=zeta))
            forest_fail("paired target changed");
        forest.active=1;
        forest.offset=dma_resolve(s_gpu.color_offset);
        forest.pitch=s_gpu.pitch;
        forest.zeta=zeta;
        forest.materials=0;
#ifdef TA_BATCH_LOCAL
        materialReuse=0;
#endif
#ifdef TA_BATTLE
        particle_factor=s_gpu.blend_color>>24;
        battle_start(extra,zeta);
#endif
    }
    forest.overlay=overlay;
    if (forest.batches && join && forest.splitCount<2) {
        forest.cuts[forest.splitCount++]=forest.batches;
    }
    if (forest.batches && join) blend=1;
    forest.first=forest.draw.vertex_count;
    forest.collecting=1;
    const uint8_t *data=(const uint8_t*)xbox_GetMemoryOffset()+t->offset;
#ifdef TA_CAMERA_BLEND
    if(camera==10) {
        data=camera_image(data,camera_palette(t));
        bytes=65536;
    }
#endif
    unsigned slot=0;
    while (slot<forest.materials && (
           ((forest.blendMask>>slot)&1)!=(blend==1) || ((forest.bc3Mask>>slot)&1)!=bc3 || forest.biases[slot]!=bias ||
           memcmp(&spec,&forest.states[slot],sizeof(spec)) ||
#ifdef TA_BATCH_LOCAL
#ifdef TA_CAMERA_BLEND
           (camera==10 ? memcmp(data,forest.copies[slot],bytes) :
           material_differs(slot,data,bytes)))) ++slot;
#else
           material_differs(slot,data,bytes))) ++slot;
#endif
#else
           memcmp(data,forest.copies[slot],bytes))) ++slot;
#endif
    if (slot==forest.materials) {
        forest.states[slot]=spec;
        forest.biases[slot]=bias;
        if (blend==1) forest.blendMask|=1u<<slot;
        if (bc3) forest.bc3Mask|=1u<<slot;
#ifdef TA_BATCH_LOCAL
        materialSource[slot]=data;
        materialSize[slot]=bytes;
#endif
        memcpy(forest.copies[slot],data,bytes);
        forest.textures[slot]=forest.copies[slot];
        ++forest.materials;
    }
    forest.slots[forest.batches]=slot;
#ifdef TA_BLEND_GPU
    if (overlay) overlay_snapshot(1);
#endif
}

static int forest_invalid_z(float z) {
#ifdef TA_BATTLE
    // The D3D12 rasterizer clips against 0..w. Leave clamped, nonfinite
    // or unsupported vertices on the existing fallback path.
    if ((forest.sample || forest.outpost) && !forest.paired && !s_gpu.depth_clamp &&
        !screen.mode && !forest.horse) return 0;
#endif
    return z<0 || z>16777215;
}
static int forest_triangle(const float *a,const float *b,const float *c,
        const float uv[4][3][2],const float *w,const float *z,const float colors[3][4],int filtered, uint32_t argb) {
    if (!forest.collecting) return 0;
    float flat[3][4], unit[3]={1,1,1}, zero[3]={0};
    static const float unused_uv[4][3][2]={0};
#ifdef TA_COMBAT_EFFECTS
    if(fx_mode){
        if(fx_mode==12){
            if(!w && !z && !colors && feedback_triangle(a,b,c,uv,argb))return !fx_verify;
            fx_publish();return 0;
        }
        if(!fx_source)uv=unused_uv;
        if(fx_mode<=2 || fx_source){
            if(fx_source && fx_mode!=14 && !(argb>>24))return !fx_verify;
            if(w || z || colors) forest_fail("unexpected flat overlay");
            for(unsigned i=0;i<3;i++) nv2a_rc_unpack(argb,flat[i]);
            colors=flat; w=unit; z=zero;
        }
        if(!colors || !w || !z || filtered) forest_fail("unexpected diffuse overlay");
    }
#endif
    if (screen.mode==6) uv=unused_uv;
    if (screen.mode) {
        if (w || z || colors || filtered) forest_fail("screen vertices");
        for (unsigned i=0;i<3;++i) nv2a_rc_unpack(argb,flat[i]);
        colors=flat; w=unit; z=zero;
    }
    if (!uv || !w || !z || !colors || !!filtered!=(
#ifdef TA_COMBAT_EFFECTS
        fx_mode ? 0 :
#endif
        screen.mode ? 0 : forest.states[forest.slots[forest.batches]].filter_linear) || forest.draw.vertex_count>59997)
        forest_fail("unexpected vertex profile");
    const float *xy[]={a,b,c};
    for (int i=0;i<3;++i) {
        if (!isfinite(z[i]) || forest_invalid_z(z[i]) || !(w[i]>0) || !isfinite(w[i]))
            forest_fail("invalid depth");
        PgraphProjectiveVertex *v=&forest.vertices[forest.draw.vertex_count++];
        v->position[0]=xy[i][0]; v->position[1]=xy[i][1];
        v->position[2]=z[i]; v->position[3]=w[i];
        memcpy(v->uv,uv[0][i],sizeof(v->uv));
        memcpy(v->diffuse,colors[i],sizeof(v->diffuse));
    }
#ifdef TA_BATTLE
#ifdef TA_COMBAT_EFFECTS
    if(fx_mode) return !fx_verify;
#endif
    if (screen.mode ? screen_check : battle_check) return 0;
#endif
    return forest.enabled && !forest.paired;
}

static void forest_transfer(uint8_t *zeta,int publish) {
    for (unsigned y=0;y<464;++y) {
        uint8_t *color=(uint8_t*)xbox_GetMemoryOffset()+forest.offset+y*2560;
        uint8_t *depth=zeta+y*2560;
        uint32_t *c=forest.planes[0]+608*y, *z=forest.planes[1]+608*y;
        if (publish) {
            memcpy(color,c,608*4);
#if TA_CHAIN >= 3
            if (forest.draw.depth_write)
#endif
            memcpy(depth,z,608*4);
        } else {
            memcpy(c,color,608*4);
            memcpy(z,depth,608*4);
        }
    }
}

static void forest_end(uint8_t *zeta) {
    if (!forest.collecting) return;
    forest.collecting=0;
    unsigned count=forest.draw.vertex_count-forest.first;
#ifdef TA_COMBAT_EFFECTS
    if(fx_mode){
        if(fx_append){
            if(count)forest.counts[forest.batches++]=count;
            else --forest.materials;
            fx_append=fx_mode=0;
            return;
        }
        if(count) ++forest.batches;
        if(!forest.batches && (fx_mode==12 || fx_mode==13 || fx_mode==14)){fx_publish();return;}
        if(!forest.batches) fx_mode=0;
        return;
    }
#endif
    if (!count) return;
    forest.counts[forest.batches++]=count;
#ifdef TA_BLEND_GPU
    if (screen.mode==6 || (!screen.mode && forest.overlay)) {
        int depth=screen.mode!=6;
        if (depth) ++overlay_draws;
        if (forest.paired) {
            PgraphProjectiveDraw pass=forest.draw;
            pass.vertex_count=count;
            unsigned slot=forest.slots[forest.batches-1], zero=0;
            if (depth) { pass=forest.states[slot]; pass.vertex_count=count; }
            double us=forest_submit(&pass,forest.vertices+forest.first,forest.textures+slot,
                overlay_check[0],depth ? overlay_check[1] : NULL,1,
                &zero,1,&count,0,depth ? 2 : 6,
                depth ? forest.states+slot : NULL,depth ? forest.biases+slot : NULL,0,0);
            if (us<0) forest_fail("overlay check");
            unsigned changed=0, peak=0, beyond=0, zd=0, zmax=0, stencil=0;
            for(unsigned y=0;y<464;y++) for(unsigned x=0;x<608;x++) {
                unsigned i=y*608+x, j=y*640+x;
                uint32_t a=overlay_check[0][i],b=forest.shadow[0][0][j];
                changed+=a!=b;
                unsigned worst=0;
                for(unsigned shift=0;shift<32;shift+=8) {
                    unsigned d=abs((int)((a>>shift)&255)-(int)((b>>shift)&255));
                    if(d>worst) worst=d;
                }
                if(worst>peak) peak=worst;
                beyond+=worst>2;
                if(depth) {
                    a=overlay_check[1][i]; b=forest.shadow[0][1][j];
                    unsigned delta=abs((int)(a>>8)-(int)(b>>8));
                    zd+=delta!=0;
                    if(delta>zmax) zmax=delta;
                    stencil+=((a^b)&255)!=0;
                }
            }
            fprintf(stderr,"[overlay] frame=%u depth=%d changed=%u beyond=%u peak=%u zd=%u zmax=%u stencil=%u\n",
                forest.sample+1,depth,changed,beyond,peak,zd,zmax,stencil);
        }
        // Flat batches share a destination until screen_begin or the next state barrier.
        if (depth) forest_flush();
        return;
    }
#endif
    if (forest.paired && screen.mode==3) {
        // Validate each pass against the live CPU with identical input, separately
        // from the hybrid frame which intentionally carries prior GPU differences.
        const uint8_t *source=(const uint8_t*)xbox_GetMemoryOffset()+screen.src;
        const uint32_t *expected=(const uint32_t*)((const uint8_t*)xbox_GetMemoryOffset()+screen.dst);
        PgraphProjectiveDraw single=forest.draw;
        single.vertex_count=count;
        double elapsed=forest_submit(&single,forest.vertices+forest.first,&source,screen.reference,NULL,
            1,forest.slots,1,&count,0,3,NULL,NULL,0,0);
        if (elapsed<0) forest_fail("reduction comparison");
        unsigned diff=0, peak=0, diagonal=0;
        for (unsigned i=0;i<256*256;++i) {
            unsigned a=screen.reference[i], b=expected[i];
            if (a==b) continue;
            ++diff;
            diagonal+=(i%256+i/256==256);
            for (unsigned ch=0;ch<32;ch+=8) {
                unsigned delta=abs((int)((a>>ch)&255)-(int)((b>>ch)&255));
                if (delta>peak) peak=delta;
            }
        }
        fprintf(stderr,"[reduce] frame=%u pass=%u diff=%u peak=%u diagonal=%u\n",
            forest.sample+1,forest.batches,diff,peak,diagonal);
        memcpy(screen.reference,expected,sizeof(screen.reference));
    }
    if (!forest.horse) return;
    forest.hash=UINT64_C(14695981039346656037);
    for (size_t i=0;i<count*sizeof(forest.vertices[0]);++i)
        forest.hash=(forest.hash^((uint8_t*)forest.vertices)[i])*UINT64_C(1099511628211);
    forest.ready=1;
    forest_flush();
}

static void forest_flush(void) {
#ifdef TA_COMBAT_EFFECTS
    if(fx_mode){ fx_publish(); return; }
#endif
    if (!forest.batches) { screen.mode=0; return; }
    if (screen.mode) {
#if TA_CHAIN >= 2
        if (screen.chain) {
            ++screen.count[1]; ++screen.count[2]; screen.count[3]+=forest.batches-2;
        } else
#endif
        screen.count[screen.mode-3]+=forest.batches;
        if (forest.enabled) screen_publish();
        ++forest.groups;
        forest.draws+=forest.batches;
        forest.batches=screen.mode=0;
        return;
    }
    uint8_t *zeta=forest.zeta;
#ifdef TA_BATCH_LOCAL
    check_sources();
#endif
    if (forest.sample==1) fprintf(stderr,"[forest] flush %u size=%u offset=%x z=%p\n",forest.batches,forest.draw.texture_width,forest.offset,zeta);
    if (forest.draw.mip_count>1) {
        forest.mipDraws+=forest.batches;
        forest.mipTris+=forest.draw.vertex_count/3;
        if (forest.sample==1) fprintf(stderr,"[mip-range] %u %u bias=%f\n",forest.draw.mip_first,forest.draw.mip_last,forest.bias);
    }
    unsigned formats=0, previous=2;
    for (unsigned i=0;i<forest.batches;++i) {
        unsigned bc3=(forest.bc3Mask>>forest.slots[i])&1;
        forest.bc3Draws+=bc3;
        ++forest.blended[(forest.blend==2 || (forest.overlay && i+1==forest.batches)) ? 2 : ((forest.blendMask>>forest.slots[i])&1)];
        formats|=1u<<bc3;
        if (i && previous!=bc3) ++forest.switches;
        previous=bc3;
    }
    forest.mixed+=formats==3;
    ++forest.groups;
    forest.draws+=forest.batches;
    if (forest.batches>forest.largest) forest.largest=forest.batches;
    if (forest.enabled) {
        if (!forest.paired) forest_transfer(zeta,0);
        else for (unsigned y=0;y<464;++y) for (unsigned p=0;p<2;++p)
            memcpy(forest.planes[p]+608*y,forest.shadow[1][p]+640*y,608*4);
#if TA_CHAIN
        static uint32_t ref[2][608*464];
        if (forest.splitCount && forest.cuts[forest.splitCount-1]==forest.batches) --forest.splitCount;
        forest.joined+=forest.splitCount;
#if defined(TA_BATTLE) && !defined(TA_BATTLE_SPEED)
        // Replay sampled wide groups as ordered 512-draw segments using
        // identical material snapshots, before publishing either plane.
        static unsigned wideSamples;
        static uint32_t wideRef[2][640*464];
        int checkWide=forest.batches>512 && (wideSamples<4 || forest.flips%97==0);
        if (checkWide) {
            ++wideSamples;
            // The live path uses 2560-byte rows. The packed paired
            // planes are neither the input nor the output in this mode.
            // Software sample draws already changed guest memory. Use the
            // pre-draw snapshot that the combined GPU submission will read.
            if (battle_check) memcpy(wideRef,battle_copy,sizeof(wideRef));
            else {
                memcpy(wideRef[0],(uint8_t*)xbox_GetMemoryOffset()+forest.offset,sizeof(wideRef[0]));
                memcpy(wideRef[1],zeta,sizeof(wideRef[1]));
            }
            unsigned vertex=0;
            for(unsigned begin=0;begin<forest.batches;begin+=512) {
                unsigned count=forest.batches-begin;
                if(count>512) count=512;
                PgraphProjectiveDraw part=forest.draw;
                part.vertex_count=0;
                for(unsigned i=0;i<count;i++) part.vertex_count+=forest.counts[begin+i];
                if (forest_submit(&part,forest.vertices+vertex,forest.textures,
                    wideRef[0],wideRef[1],forest.materials,forest.slots+begin,count,forest.counts+begin,
                    forest.bias,forest.blend,forest.states,forest.biases,forest.bc3Mask,forest.blendMask)<0)
                    forest_fail("wide reference");
                vertex+=part.vertex_count;
            }
        }
#endif
        if (forest.paired && forest.splitCount) {
            memcpy(ref,forest.planes,sizeof(ref));
            unsigned begin=0, vertex=0;
            for (unsigned part=0;part<=forest.splitCount;part++) {
                unsigned end=part==forest.splitCount ? forest.batches : forest.cuts[part];
                PgraphProjectiveDraw segment=forest.draw;
                segment.vertex_count=0;
                for(unsigned i=begin;i<end;i++) segment.vertex_count+=forest.counts[i];
                if (forest_submit(&segment,forest.vertices+vertex,forest.textures,
                    ref[0],ref[1],forest.materials,forest.slots+begin,end-begin,forest.counts+begin,
                    forest.bias,forest.blend,forest.states,forest.biases,forest.bc3Mask,forest.blendMask)<0)
                    forest_fail("split reference");
                vertex+=segment.vertex_count;
                begin=end;
            }
        }
#endif
        double us=forest_submit(&forest.draw,forest.vertices,forest.textures,
            forest.planes[0],forest.planes[1],forest.materials,forest.slots,forest.batches,forest.counts,forest.bias,
#ifdef TA_BATTLE
#ifdef TA_COMBAT_EFFECTS
            battle_kind==18 ? 118u :
            (battle_kind==10 || battle_kind==11) ? 111u :
            (battle_kind==3 || battle_kind==8 || battle_kind==13 ||
             battle_kind==14 || battle_kind==15 || battle_kind==16 || battle_kind==17) ? 100u+battle_kind :
#endif
            battle_kind==13 ? 1 :
            battle_kind==9 ? (10u | (particle_factor<<8)) : battle_kind==8 ? 9 :
            (battle_kind==3 || battle_kind==6) ? 8 :
#endif
            forest.blend,
            forest.states,forest.biases,forest.bc3Mask,forest.blendMask);
        forest.gpu_us+=us;
        if (us<0) forest_fail("GPU submit");
#ifdef TA_BATTLE
        if (battle_check) battle_compare();
#endif
#if TA_CHAIN
#if defined(TA_BATTLE) && !defined(TA_BATTLE_SPEED)
        if (checkWide) {
            const uint32_t *actualColor=battle_check ? battle_copy[0] :
                (uint32_t*)((uint8_t*)xbox_GetMemoryOffset()+forest.offset);
            const uint32_t *actualDepth=battle_check ? battle_copy[1] : (uint32_t*)zeta;
            for (unsigned y=16;y<464;y++) {
                unsigned start=y*640+32;
                if (memcmp(wideRef[0]+start,actualColor+start,576*4) ||
                    memcmp(wideRef[1]+start,actualDepth+start,576*4))
                    forest_fail("wide color/depth differs from split draws");
            }
            fprintf(stderr,"[wide-match] flip=%u batches=%u vertices=%u\n",forest.flips,forest.batches,forest.draw.vertex_count);
        }
#endif
        if (forest.paired && forest.splitCount && memcmp(ref,forest.planes,sizeof(ref))) {
            for(unsigned p=0;p<2;p++) {
                unsigned n=0;
                for(unsigned i=0;i<608*464;i++) if(ref[p][i]!=forest.planes[p][i]) {
                    if(n<3) fprintf(stderr,"[diff] p=%u i=%u split=%08x combined=%08x\n",p,i,ref[p][i],forest.planes[p][i]);
                    ++n;
                }
                fprintf(stderr,"[diff] p=%u n=%u frame=%u cuts=%u %u,%u batches=%u verts=%u mats=%u overlay=%u\n",
                    p,n,forest.sample+1,forest.splitCount,forest.cuts[0],forest.cuts[1],forest.batches,
                    forest.draw.vertex_count,forest.materials,forest.overlay);
            }
            forest_fail("combined color/depth differs from split draws");
        }
#endif
#if TA_CHAIN >= 3
        if (!forest.draw.depth_write) {
            if (forest.blend!=2) forest_fail("unexpected read-only depth state");
            ++forest.omitted;
            if (forest.paired) for (unsigned y=0;y<464;y++)
                if (memcmp(forest.planes[1]+608*y,forest.shadow[1][1]+640*y,608*4))
                    forest_fail("read-only depth modified");
        }
#endif
        if (forest.paired) {
            for (unsigned y=0; y<464; ++y) {
                for (unsigned plane=0;plane<2;++plane)
                    memcpy(forest.shadow[1][plane]+640*y,forest.planes[plane]+608*y,608*4);
            }
        } else {
            forest_transfer(zeta,1);
            s_gpu.tris_drawn+=forest.draw.vertex_count/3;
            s_gpu.drawn_offset=s_gpu.color_offset;
            s_gpu.drawn_pitch=s_gpu.pitch;
        }
    }
    forest.batches=0;
}

static void forest_flip(uint32_t base,uint32_t pitch) {
    forest_flush();
    forest.active=0;
    screen.small=0;
    openingForest=sawProjective=forest.outpost=0;
    ++forest.flips;
    if (!forest.ready || forest.offset!=base || forest.pitch!=pitch) return;
    forest.ready=0;
    ++forest.sample;
#if TA_CHAIN
    fprintf(stderr,"[chain] frame=%u merged=%u\n",forest.sample,forest.joined);
    forest.joined=0;
    fprintf(stderr,"[barrier] frame=%u sync=%u vertex=%u\n",forest.sample,forest.barriers,forest.aliases);
    forest.barriers=forest.aliases=0;
#if TA_CHAIN >= 3
    fprintf(stderr,"[readonly] frame=%u skipped=%u\n",forest.sample,forest.omitted);
    forest.omitted=0;
#endif
#if TA_CHAIN >= 2
    fprintf(stderr,"[screen-chain] frame=%u merged=%u\n",forest.sample,screen.merged);
    screen.merged=0;
#endif
#endif
#ifdef TA_BLEND_GPU
    fprintf(stderr,"[blends] frame=%u dxt=%u flat=%u\n",forest.sample,overlay_draws,screen.count[3]);
    overlay_draws=0;
#endif
#ifdef TA_DEPTH_MASK
    fprintf(stderr,"[depth] frame=%u C=%u B=%u checked=%u\n",forest.sample,depth_calls[0],depth_calls[1],depth_checks);
    depth_calls[0]=depth_calls[1]=depth_checks=0;
#endif
    if (forest.sample==1) fprintf(stderr,"[options] cache=%d screen=%d downsample=%d\n",!forestOptions.uncached,forestOptions.screenPasses,forestOptions.downsample);
    fprintf(stderr,"[forest] sample=%u flip=%u ms=%llu hash=%016llx gpu_us=%.3f\n",
            forest.sample,forest.flips,(unsigned long long)clock(),(unsigned long long)forest.hash,forest.gpu_us);
    fprintf(stderr,"[groups] draws=%u submissions=%u largest=%u\n",forest.draws,forest.groups,forest.largest);
    fprintf(stderr,"[mips] draws=%u tris=%u\n",forest.mipDraws,forest.mipTris);
    fprintf(stderr,"[bc3] enabled=%d draws=%u mixed=%u switches=%u\n",forestOptions.dxt5,forest.bc3Draws,forest.mixed,forest.switches);
    forest.bc3Draws=forest.mixed=forest.switches=0;
    forest.mipDraws=forest.mipTris=0;
    fprintf(stderr,"[screen] down=%u add=%u alpha=%u\n",screen.count[0],screen.count[1],screen.count[2]);
    memset(screen.count,0,sizeof(screen.count));
    fprintf(stderr,"[alpha] BC1=%u DXT3=%u\n",forest.blended[1],forest.blended[2]);
    memset(forest.blended,0,sizeof(forest.blended));
    forest.draws=forest.groups=forest.largest=0;
    forest.gpu_us=0;
    if (forest.paired) {
        unsigned mismatch=0, changed=0, beyond=0, maximum=0;
        const uint8_t *actual=(const uint8_t*)xbox_GetMemoryOffset()+base;
        for (unsigned y=16;y<464;++y) {
            const uint32_t *row=(const uint32_t*)(actual+y*pitch);
            for (unsigned x=32;x<608;++x) {
                unsigned i=y*640+x;
                uint32_t a=forest.shadow[0][0][i], b=forest.shadow[1][0][i];
                mismatch+=a!=row[x];
                changed+=!!((a^b)&0xffffff);
                unsigned worst=0;
                for (int k=0;k<24;k+=8) {
                    unsigned delta=abs((int)((a>>k)&255)-(int)((b>>k)&255));
                    if (delta>worst) worst=delta;
                }
                beyond+=worst>2;
                if (worst>maximum) maximum=worst;
            }
        }
        fprintf(stderr,"[paired] sample=%u control=%u changed=%u beyond=%u max=%u\n",
                forest.sample,mismatch,changed,beyond,maximum);
    }
    if (forest.sample<=48) {
        char path[1024];
        snprintf(path,sizeof(path),"%s/frame-%03u.bgra",FOREST_OPTION(TA_FOREST_DIR),forest.sample);
        FILE *f=fopen(path,"wb");
        if (!f) forest_fail("frame capture");
        const uint8_t *surface=(const uint8_t*)xbox_GetMemoryOffset()+base;
        for (unsigned y=0;y<464;++y)
            if (fwrite(surface+y*pitch,4,608,f)!=608) forest_fail("short write");
        fclose(f);
    }
}

static void forest_clear_depth(uint8_t *z,unsigned x0,unsigned x1,unsigned y0,unsigned y1,unsigned mask) {
    if (!forest.paired || !forest.active || z!=forest.zeta) return;
    if (x1>=640 || y1>=480 || s_gpu.zeta_pitch!=2560) forest_fail("clear bounds");
    for (int i=0;i<2;++i) for (unsigned y=y0;y<=y1;++y) for (unsigned x=x0;x<=x1;++x) {
        uint32_t *p=&forest.shadow[i][1][640*y+x];
        *p=(*p & ~mask) | (s_gpu.clear_zeta & mask);
    }
}
