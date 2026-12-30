/* Staged only into the portable draw loop. Do not change guest rendering.
 * Its downsample needs the original text and its framebuffer remains observable. */
#include "title_frame.h"

static TaTitleFrame ta_recording;

/* Remember which strings the game put in its cache. Addresses and UVs vary
 * as the title changes focus. A later reuse of the slot supersedes its name. */
static SRWLOCK ta_names_lock = SRWLOCK_INIT;
static struct { uint32_t origin; char text[16]; } ta_names[32];
static unsigned ta_next_name;

void ta_title_write(unsigned origin, unsigned face, unsigned size, const uint16_t *wide)
{
    char text[16] = {0};
    if (face==1 && (size==18 || size==20)) {
        for (unsigned i=0; i<sizeof text; ++i) {
            if (!wide[i]) break;
            if (i==sizeof text-1 || wide[i]<32 || wide[i]>126) { text[0]=0; break; }
            text[i]=(char)wide[i];
        }
    }
    AcquireSRWLockExclusive(&ta_names_lock);
    unsigned slot=0;
    while (slot<32 && ta_names[slot].origin!=origin) ++slot;
    if (slot==32) slot=ta_next_name++%32;
    ta_names[slot].origin=origin;
    memcpy(ta_names[slot].text,text,sizeof text);
    ReleaseSRWLockExclusive(&ta_names_lock);
}

static int ta_title_lookup(unsigned origin, int row, char *label)
{
    static const char *const expected[] = {"New Game","Load Game","More"};
    int ok=0;
    AcquireSRWLockShared(&ta_names_lock);
    for (unsigned i=0; i<32; ++i) {
        if (ta_names[i].origin!=origin) continue;
        ok=!strcmp(ta_names[i].text,expected[row]);
        if (ok) memcpy(label,ta_names[i].text,sizeof ta_names[i].text);
        break;
    }
    ReleaseSRWLockShared(&ta_names_lock);
    return ok;
}

int ta_title_take(TaTitleFrame *out, uint32_t surface, uint32_t pitch)
{
    int complete = ta_recording.count == 7 && ta_recording.surface == surface && pitch == 2560;
    if (complete) *out = ta_recording;
    ta_recording.count = 0;
    return complete;
}

/* Top edge of a nonprojective screen strip. Derive the ink rectangle from
 * live A8 coverage because selection changes both the size and cache location.
 * Reject other screens, fades that use different passes, and unfamiliar layouts. */
static void ta_title_triangle(const float *a, const float *b, const float *c,
                              const float uv[4][3][2], uint32_t color)
{
    if (!uv || a[1] != b[1] || !(b[0] > a[0] && c[0] == a[0] && c[1] > a[1]) ||
        s_gpu.pitch != 2560 || s_gpu.sample_mask != 1 || s_gpu.transform_mode != 4 ||
        s_gpu.idx_count != 4 || s_gpu.prim != NV_PRIM_TRIANGLE_STRIP) return;
    TaTitleFrame *f = &ta_recording;
    const uint32_t dst = dma_resolve(s_gpu.color_offset);
    const Texture *t = texture_stage(0);
    if (f->count == 6 && f->surface == dst && color == 0xff7f7f7fu) {
        const uint32_t *image = menu_glow_source(a,b,c,uv);
        if (image) {
            for (unsigned y=0; y<64; ++y)
                memcpy(f->glow[y], image+(y+4)*256+132, 64*sizeof(uint32_t));
            ++f->count;
            return;
        }
    }
    if (!t->valid || t->format_word != 0x11f29 || t->pitch != 512 ||
        t->width != 512 || t->height != 512 || !s_gpu.blend_enable ||
        s_gpu.blend_sfactor != NV097_BLEND_SRC_ALPHA ||
        s_gpu.blend_dfactor != NV097_BLEND_ONE_MINUS_SRC_ALPHA ||
        s_gpu.depth_write || s_gpu.alpha_enabled || s_gpu.depth_func != 0x207 ||
        s_gpu.clip_x != 32 || s_gpu.clip_y != 16 || s_gpu.clip_w != 576 ||
        s_gpu.clip_h != 448 || surface_bpp() != 4 || s_gpu.color_write_disabled ||
        s_gpu.stencil_enabled || !s_gpu.combiner_ready ||
        !nv2a_rc_is_double_modulate(&s_gpu.combiner)) return;

    unsigned n = f->count;
    f->count = 0;
    if (n >= 6 || (n && dst != f->surface)) return;
    unsigned row = n/2;
    int shadow = !(n & 1);
    float top = 318.f + 26.f*row + (shadow ? 2.f : 0.f);
    if (!(fabsf(a[1]-top)<1.f && a[0]>24 && a[0]<55 && b[0]>345 && b[0]<410 &&
          c[1]-a[1]>=19 && c[1]-a[1]<=23) ||
        ((color & 0xffffffu)==0) != shadow) return;
    const float (*tc)[2] = uv[0];
    if (!(tc[0][0] == 1 && tc[0][1] >= 0 && tc[1][0] >= 278 && tc[1][0] <= 340 &&
          tc[1][1] == tc[0][1] && tc[2][0] == tc[0][0] && tc[2][1] <= 512 &&
          (tc[2][1]-tc[0][1] == 19 || tc[2][1]-tc[0][1] == 21))) return;
    const uint64_t limit = (uint64_t)XBOX_CONTIG_BASE + xbox_ContiguousAllocatedBytes();
    if (t->offset < XBOX_CONTIG_BASE || (uint64_t)t->offset+512*512 > limit ||
        dst < XBOX_CONTIG_BASE || (uint64_t)dst+640*464*4 > limit) return;
    const uint8_t *mem = (const uint8_t*)xbox_GetMemoryOffset();
    if (!ta_title_lookup(t->offset+(uint32_t)tc[0][1]*512+1,row,f->text[row])) return;
    int x0=512, y0=512, x1=0, y1=0;
    for (int y=(int)tc[0][1]; y<(int)tc[2][1]; ++y) {
        const uint8_t *line = mem+t->offset+y*512;
        for (int x=1; x<(int)tc[1][0]; ++x) {
            if (line[x]<12) continue;
            if (x<x0) x0=x;
            if (x>=x1) x1=x+1;
            if (y<y0) y0=y;
            if (y>=y1) y1=y+1;
        }
    }
    /* English NA title. Reject unrelated masks, including the legal scroll. */
    if (y1-y0 < 11 || y1-y0 > 17 ||
        (row==2 ? (x1-x0<52 || x1-x0>69) : (x1-x0<110 || x1-x0>134))) return;
    float sx = (b[0]-a[0])/(tc[1][0]-1), sy = (c[1]-a[1])/(tc[2][1]-tc[0][1]);
    TaTitleRun r = {
        (int)lroundf((a[0]+(x0-1)*sx)*2.25f),
        (int)lroundf((a[1]+(y0-tc[0][1])*sy)*2.25f),
        (int)lroundf((x1-x0)*sx*2.25f),
        (int)lroundf((y1-y0)*sy*2.25f), color
    };
    if (r.x<TA_BAND_X*9/4 || r.x+r.w>(TA_BAND_X+TA_BAND_W)*9/4 ||
        r.y<TA_BAND_Y*9/4 || r.y+r.h>(TA_BAND_Y+TA_BAND_H)*9/4) return;
    if (!shadow) {
        const TaTitleRun *s = &f->run[n-1];
        if (s->w!=r.w || s->h!=r.h || abs(s->x-r.x-5)>1 || abs(s->y-r.y-5)>1) return;
    }
    if (!n) {
        f->surface = dst;
        for (int y=0; y<TA_BAND_H; ++y)
            memcpy(f->background[y],mem+dst+((y+TA_BAND_Y)*640+TA_BAND_X)*4,TA_BAND_W*4);
    }
    f->run[n]=r;
    f->count=n+1;
}
