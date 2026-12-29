// Standalone host checks. Uses only the pinned clip and primitive helpers.
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "nv2a_projective_clip.h"
#include "nv2a_primitive.h"
#include "forest_clip.h"

#define XBOX_CONTIG_BASE 128u
static uint8_t ram[4096];
static unsigned limit;
static const uint8_t *xbox_GetMemoryOffset(void) { return ram; }
static unsigned xbox_ContiguousAllocatedBytes(void) { return limit - XBOX_CONTIG_BASE; }

typedef struct { unsigned offset, type, size, stride; } VertexAttr;
static struct {
    unsigned idx_count, prim, sample_mask, inline_active;
    unsigned clip_x, clip_y, clip_w, clip_h;
    uint16_t idx[33];
    float composite[16], viewport_offset[4];
    VertexAttr attr[3];
} s_gpu;
#define TA_COMBAT_EFFECTS 1
#define TA_BATTLE 1
typedef struct { float position[4], uv[2], diffuse[4]; } PgraphProjectiveVertex;
static struct {
    int enabled, collecting, paired;
    unsigned first;
    struct { unsigned vertex_count; } draw;
    PgraphProjectiveVertex vertices[9];
    uint8_t *zeta;
} forest;
static int battle_check, fx_mode;
static uint8_t *forest_override;
static struct { int mode; } screen;
static int forest_invalid_z(float z) { return z < 0 || z > 16777215; }
static int fixed_enabled, fixed_smooth;
static const VertexAttr *texcoord_attr(void) { return s_gpu.attr+1; }
static const VertexAttr *color_attr(void) { return s_gpu.attr+2; }
static void texcoord_to_texel(unsigned stage, const float in[4], float out[2]) {
    assert(stage == 0);
    out[0] = 64 * in[0]; out[1] = 32 * in[1];
}
static unsigned emitted, crossed, stop_after;
static uint8_t depth_target;
static const float clip_bounds[4] = {2, 102, 3, 103};
static void raster_triangle(const float *a, const float *b, const float *c,
        uint32_t argb, const float uv[4][3][2], const float w[3], const float depth[3],
        uint8_t *zeta, const float colors[3][4]) {
    const float *xy[] = {a,b,c};
    unsigned tri[3];
    assert(nv2a_primitive_triangle(s_gpu.prim,s_gpu.idx_count,emitted,tri));
    assert(zeta == &depth_target);
    for (unsigned i = 0; i < 3; ++i) {
        unsigned k = s_gpu.idx[tri[i]];
        float raw[5];
        memcpy(raw, ram+s_gpu.attr[0].offset+k*20, sizeof(raw));
        const uint8_t *q = ram + color_attr()->offset + k*4;
        uint32_t packed;
        memcpy(&packed,q,4);
        if (!i) assert(argb == packed);
        assert(w[i] == 0.5f && depth[i] == raw[2]*0.5f);
        for (unsigned axis = 0; axis < 2; ++axis) {
            float p = raw[axis]*0.5f + s_gpu.viewport_offset[axis];
            assert(xy[i][axis] == truncf(p*16)/16);
            assert(uv[0][i][axis] == raw[3+axis]*(axis ? 32 : 64));
            for (unsigned s = 1; s < 4; ++s) assert(uv[s][i][axis] == 0);
        }
        assert(colors[i][0] == q[2]/255.f && colors[i][1] == q[1]/255.f &&
               colors[i][2] == q[0]/255.f && colors[i][3] == q[3]/255.f);
    }
    if (forest.enabled) forest.draw.vertex_count += 3; // Model reference acceptance.
    if (++emitted == stop_after) forest.collecting = 0;
}
static void raster_clipped(const Nv2aClipVertex *v, uint32_t argb, int smooth,
                           int textured, uint8_t *zeta) {
    (void)argb;
    Nv2aClipVertex out[NV2A_CLIPPED_TRIANGLE_MAX];
    assert(smooth && textured && zeta == &depth_target);
    assert(forest_clip(v,clip_bounds,out) > 0);
    ++crossed;
}
#include "short_strips.h"

static void reset_strip(unsigned n) {
    memset(&s_gpu,0,sizeof(s_gpu));
    limit = sizeof(ram);
    emitted = crossed = stop_after = 0;
    forest.collecting = fixed_enabled = fixed_smooth = 1;
    s_gpu.idx_count = n;
    s_gpu.prim = NV_PRIM_TRIANGLE_STRIP;
    s_gpu.sample_mask = 1;
    s_gpu.attr[0] = (VertexAttr){128,2,3,20};
    s_gpu.attr[1] = (VertexAttr){140,2,2,20};
    s_gpu.attr[2] = (VertexAttr){2048,0,4,4};
    s_gpu.clip_x = 2; s_gpu.clip_y = 3;
    s_gpu.clip_w = s_gpu.clip_h = 100;
    s_gpu.composite[0] = s_gpu.composite[5] = s_gpu.composite[10] = 1;
    s_gpu.composite[15] = 2;
    s_gpu.viewport_offset[0] = 2; s_gpu.viewport_offset[1] = 3;
    for (unsigned i = 0; i < n; ++i) {
        unsigned k = s_gpu.idx[i] = (uint16_t)(i+5);
        float raw[5] = {k+0.07f, k+1.1875f, (float)(k*k), 0.25f*i, 0.5f*k};
        uint32_t color = 0xf9102030u + k*0x010101u;
        memcpy(ram+128+k*20,raw,sizeof(raw));
        memcpy(ram+2048+k*4,&color,4);
    }
}

static void check_direct(void) {
    // The first triangle still takes the reference path. For this test,
    // explicitly model its three collected vertices in the stub batch.
    reset_strip(4);
    forest.enabled = 1;
    forest.zeta = &depth_target;
    forest.first = forest.draw.vertex_count = 3;
    assert(!strip_direct_ready(&depth_target));
    forest.draw.vertex_count = 6;
    assert(strip_direct_ready(&depth_target) && !strip_direct_ready(NULL));
    #define BLOCK(field) do { field = 1; assert(!strip_direct_ready(&depth_target)); field = 0; } while (0)
    BLOCK(forest.paired);
    BLOCK(screen.mode);
    BLOCK(fx_mode);
    BLOCK(battle_check);
    #undef BLOCK
    forest_override = &depth_target;
    assert(!strip_direct_ready(&depth_target));
    forest_override = NULL;
    forest.draw.vertex_count = 7;
    assert(!strip_direct_ready(&depth_target));
    forest.draw.vertex_count = 6;
    // Exercise the direct path on the reversed odd triangle.
    const unsigned order[3] = {2,1,3};
    Nv2aClipVertex v[4] = {0};
    float xy[4][2] = {{0,0},{2,3},{102,3},{2,103}};
    float z[] = {0,1,2,16777215}, w[] = {0,1,2,3};
    for (unsigned i = 1; i < 4; ++i) {
        v[i].uv[0][1] = i*0.25f;
        v[i].diffuse[0] = i*0.125f;
    }
    PgraphProjectiveVertex dst[3], expected[3] = {
        {{102,3,2,2},{0,0.5f},{0.25f,0,0,0}},
        {{2,3,1,1},{0,0.25f},{0.125f,0,0,0}},
        {{2,103,16777215,3},{0,0.75f},{0.375f,0,0,0}}
    };
    #define EMIT() strip_emit(dst,order,v,xy,z,w,clip_bounds)
    assert(EMIT()==3 && !memcmp(dst,expected,sizeof(dst)));
    xy[3][1] = 3;
    assert(EMIT()==0);
    xy[3][1] = 104;
    assert(EMIT()==-1);
    xy[3][1] = NAN;
    assert(EMIT()==-1);
    xy[3][1] = 103;
    z[3] = -1;
    assert(EMIT()==-1);
    z[3] = INFINITY;
    assert(EMIT()==-1);
    z[3] = 4;
    w[3] = 0;
    assert(EMIT()==-1);
    w[3] = NAN;
    assert(EMIT()==-1 && !memcmp(dst,expected,sizeof(dst)));
    #undef EMIT

    // First triangle through the stub, then two direct appends filling
    // exactly the last free slot. Alternate y so no triangle collapses.
    reset_strip(5);
    forest.first = forest.draw.vertex_count = 0;
    for (unsigned i = 0; i < 5; ++i) {
        float y = i&1 ? 18.f : 36.f;
        memcpy(ram + 128 + s_gpu.idx[i]*20 + 4,&y,4);
    }
    assert(collect_fixed_strip(&depth_target) == 3);
    assert(emitted == 1 && !crossed && forest.draw.vertex_count == 9);
    const unsigned source[6] = {7,6,8,7,8,9};
    for (unsigned i = 0; i < 6; ++i) {
        const PgraphProjectiveVertex *p = &forest.vertices[i+3];
        unsigned k = source[i];
        assert(p->position[0] == 2.f + k*0.5f);
        assert(p->position[1] == (k&1 ? 21.f : 12.f));
        assert(p->position[2] == k*k*0.5f && p->position[3] == 0.5f);
        assert(p->uv[0] == (k-5)*16.f && p->uv[1] == k*16.f);
        assert(p->diffuse[3] == 249/255.f);
    }
    memset(&forest,0,sizeof(forest));
}

int main(void) {
    check_direct();
    for (unsigned n = 3; n <= 32; ++n) {
        reset_strip(n);
        assert(collect_fixed_strip(&depth_target) == n-2);
        assert(emitted == n-2 && !crossed);
    }
    reset_strip(32);
    stop_after = 3;
    assert(collect_fixed_strip(&depth_target) == 3 && emitted == 3);
    reset_strip(3);
    float x = -10;
    memcpy(ram+128+5*20,&x,4);
    assert(collect_fixed_strip(&depth_target) == 1 && crossed == 1 && emitted == 0);
    reset_strip(32);
    s_gpu.viewport_offset[0] = -128;
    assert(collect_fixed_strip(&depth_target) == 30 && !crossed && !emitted);
    assert(!strip_reject(3,2,2) && strip_reject(2,6,10));
    reset_strip(3);
    limit = 2048 + 8*4;
    assert(collect_fixed_strip(&depth_target) == 1 && emitted == 1);
    #define MISS(change) do { reset_strip(8); change; \
        assert(collect_fixed_strip(&depth_target) == 0 && !emitted && !crossed); } while (0)
    MISS(s_gpu.idx_count=2);
    MISS(s_gpu.idx_count=33);
    MISS(s_gpu.prim=NV_PRIM_TRIANGLES);
    MISS(s_gpu.idx[7]++);
    MISS(s_gpu.idx[0]=65535);
    MISS(s_gpu.attr[1].offset++);
    MISS(s_gpu.attr[2].type=4);
    MISS(s_gpu.attr[0].stride=24);
    MISS(s_gpu.inline_active=1);
    MISS(s_gpu.sample_mask=3);
    MISS(fixed_enabled=0);
    MISS(fixed_smooth=0);
    MISS(forest.collecting=0);
    MISS(limit=2048 + 13*4 - 1);
    MISS(s_gpu.attr[2].offset=0xfffffffcu);
    MISS(s_gpu.composite[0]=INFINITY);
    float bad = NAN;
    MISS(memcpy(ram+128+12*20+16,&bad,4));
    puts("Short fixed strips passed");
    return 0;
}
