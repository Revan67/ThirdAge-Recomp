#ifndef THIRDAGE_MENU_PASS_H
#define THIRDAGE_MENU_PASS_H

// Read-only-depth menu and reward layers. Publish every guest draw before
// the next software draw or framebuffer sampler can consume its result.
typedef enum {
    MENU_NONE, MENU_PARTICLES, MENU_DIFFUSE, MENU_BC2, MENU_BC3,
    MENU_REDUCE, MENU_ADD, MENU_GLOW
} MenuMode;

#ifndef __cplusplus
extern int forest_menu(MenuMode, const PgraphProjectiveVertex*, unsigned,
                       const uint8_t*, unsigned, unsigned, uint32_t*, const uint32_t*);
static struct {
    MenuMode mode;
    int glow;
    unsigned count;
    uint32_t *color;
    const uint32_t *depth;
    const uint8_t *texture;
    PgraphProjectiveVertex vertices[3 * 256];
} menu;

static int menu_projective_options(void)
{
    static int enabled = -1;
    if (enabled < 0) {
        const char *uv = getenv("RECOMP_NV2A_SIGNED_UV");
        const char *alpha = getenv("RECOMP_NV2A_PROJECTIVE_ALPHA");
        enabled = uv && !strcmp(uv, "1") && alpha && !strcmp(alpha, "1");
    }
    return enabled;
}

static MenuMode menu_mode(int projective, const Texture *t)
{
    const Nv2aCombiner *p = &s_gpu.combiner;
    // After the opening horse, forest.sample stays nonzero. Later menus reuse
    // large screen-space panels with clamped textures over an active scene.
    // Keep particles, flat fills and reduction passes on their existing paths.
    // The normal material, depth, alpha and coverage tests still apply.
    const int strip = s_gpu.prim == NV_PRIM_TRIANGLE_STRIP && s_gpu.idx_count == 4;
    if ((forest.sample || forest.active) &&
        (projective != 2 || !strip || s_gpu.sample_mask != 1 ||
         (t->format_word != 0x07910e29 && t->format_word != 0x07710e29 &&
          t->format_word != 0x05510e29)))
        return MENU_NONE;
    const int main = s_gpu.pitch == 2560 && s_gpu.clip_x == 32 && s_gpu.clip_y == 16 &&
                     s_gpu.clip_w == 576 && s_gpu.clip_h == 448;
    if (forest.collecting || forest.paired || forest_override ||
        FOREST_OPTION(TA_PAIR) || s_gpu.color_write_disabled ||
        surface_bpp() != 4 || s_gpu.depth_write || s_gpu.depth_clamp || s_gpu.stencil_enabled ||
        !s_gpu.blend_enable || s_gpu.blend_equation != NV097_BLEND_FUNC_ADD ||
        s_gpu.blend_sfactor != NV097_BLEND_SRC_ALPHA || !s_gpu.combiner_ready ||
        !p->configured || p->control != 1 || p->final[0] != 12 || p->final[1] != 0x1c80)
        return MENU_NONE;

    if (!projective) {
        if (s_gpu.transform_mode != 4 || !strip ||
            s_gpu.alpha_enabled || s_gpu.depth_func != 0x207 || s_gpu.blend_dfactor != NV097_BLEND_ONE ||
            s_gpu.sample_mask != 1 || !nv2a_rc_is_double_modulate(p) || !t->valid ||
            t->format_word != 0x11e29 || t->addr_u != 3 || t->addr_v != 3 || t->pitch != t->width * 4)
            return MENU_NONE;
        if (main && t->width == 256 && t->height == 256) return MENU_ADD;
        if (forestOptions.downsample && t->width == 640 && t->height == 480 &&
            s_gpu.pitch == 1024 && !s_gpu.clip_x && !s_gpu.clip_y &&
            s_gpu.clip_w == 256 && s_gpu.clip_h == 256) return MENU_REDUCE;
        return MENU_NONE;
    }

    if (projective != 2 || s_gpu.transform_mode != 6 || !main || !menu_projective_options() ||
        s_gpu.shade_mode != 0x1d01 || !s_gpu.depth_enabled || s_gpu.zeta_pitch != 2560 ||
        (s_gpu.format & 0xff0u) != 0x120u || s_gpu.blend_dfactor != NV097_BLEND_ONE_MINUS_SRC_ALPHA ||
        ((s_gpu.depth_range_written & 1) && s_gpu.depth_min != 0) ||
        ((s_gpu.depth_range_written & 2) && s_gpu.depth_max != 16777215.f))
        return MENU_NONE;
    if (s_gpu.depth_func == 0x206 && !s_gpu.alpha_enabled && s_gpu.prim == NV_PRIM_QUADS &&
        s_gpu.sample_mask == 1 && nv2a_rc_is_double_modulate(p) && t->valid &&
        t->format_word == 0x06610e29 && t->width == 64 && t->height == 64 &&
        t->addr_u == 1 && t->addr_v == 1) return MENU_PARTICLES;

    if (!strip || s_gpu.depth_func != 0x207 || !s_gpu.alpha_enabled ||
        s_gpu.alpha_func != 0x206 || s_gpu.alpha_ref != 2) return MENU_NONE;
    if (!s_gpu.sample_mask && !p->shader && p->rgb_in[0] == 0x04200000 &&
        p->alpha_in[0] == 0x2014 && p->rgb_out[0] == 0xc00 && p->alpha_out[0] == 0xc00)
        return MENU_DIFFUSE;
    if (s_gpu.sample_mask != 1 || p->shader != 1 || p->rgb_in[0] != 0x08040000 ||
        p->alpha_in[0] != 0x18140000 || p->rgb_out[0] != 0x10c00 || p->alpha_out[0] != 0xc00 ||
        !t->valid || t->addr_u != 3 || t->addr_v != 3) return MENU_NONE;
    switch (t->format_word) {
    case 0x08810f29: return forestOptions.dxt5 && t->width == 256 && t->height == 256 ? MENU_BC3 : MENU_NONE;
    case 0x08810e29: return t->width == 256 && t->height == 256 ? MENU_BC2 : MENU_NONE;
    case 0x07910e29: return t->width == 512 && t->height == 128 ? MENU_BC2 : MENU_NONE;
    case 0x07710e29: return t->width == 128 && t->height == 128 ? MENU_BC2 : MENU_NONE;
    case 0x05510e29: return t->width == 32 && t->height == 32 ? MENU_BC2 : MENU_NONE;
    default: return MENU_NONE;
    }
}

// The title magnifies the last 64x64 reduction inside a shared 256x256
// texture. Match the exact subrectangle and its mapping on both triangles.
static int menu_glow_triangle(const float *a, const float *b, const float *c,
                              const float uv[4][3][2])
{
    const float *xy[] = {a,b,c};
    if ((texture_stage(0)->filter & 0x0f000000u) != 0x02000000u) return 0;
    for (unsigned i = 0; i < 3; ++i) {
        const float x = xy[i][0], y = xy[i][1];
        if ((x != 32.5f && x != 608.5f) || (y != 16.5f && y != 464.5f) ||
            uv[0][i][0] != (x == 32.5f ? 132.f : 196.f) ||
            uv[0][i][1] != (y == 16.5f ? 4.f : 68.f)) return 0;
    }
    return 1;
}

static const uint32_t *menu_glow_source(const float *a, const float *b, const float *c,
                                         const float uv[4][3][2])
{
    const Texture *t = texture_stage(0);
    if (!menu_glow_triangle(a,b,c,uv) || menu_mode(0,t) != MENU_ADD) return NULL;
    const uint64_t src = t->offset, last = src + 256*256*4;
    const uint64_t dst = dma_resolve(s_gpu.color_offset);
    if ((src & 3) || src < XBOX_CONTIG_BASE ||
        last > (uint64_t)XBOX_CONTIG_BASE + xbox_ContiguousAllocatedBytes() ||
        (src < dst + 464*2560 && dst < last)) return NULL;
    return (const uint32_t*)((const uint8_t*)xbox_GetMemoryOffset() + src);
}

// Match FogPass. Sample at texel centers and keep every tap inside the
// reduction, including at the edges where an unrelated image abuts it.
static uint32_t menu_glow_sample(const uint32_t *image, float u, float v)
{
    u = fminf(195.f, fmaxf(132.f, u - 0.5f));
    v = fminf(67.f, fmaxf(4.f, v - 0.5f));
    const unsigned x = (unsigned)u, y = (unsigned)v;
    const unsigned dx = x < 195, dy = y < 67 ? 256 : 0;
    const uint32_t *p = image + y*256 + x;
    uint32_t color = 0xff000000u;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const float a = (p[0] >> shift) & 255, b = (p[dx] >> shift) & 255;
        const float c = (p[dy] >> shift) & 255, d = (p[dy+dx] >> shift) & 255;
        const float top = a + (b-a)*(u-x), bottom = c + (d-c)*(u-x);
        color |= (uint32_t)(top + (bottom-top)*(v-y) + 0.5f) << shift;
    }
    return color;
}

static int menu_begin(int projective, uint8_t *zeta)
{
    if (!FOREST_OPTION(TA_D3D12) || (!projective && !forestOptions.screenPasses)) return 0;
    const Texture *t = texture_stage(0);
    MenuMode mode = menu_mode(projective, t);
    if (!mode || (projective && !zeta)) return 0;
    const uint64_t dst = dma_resolve(s_gpu.color_offset);
    const uint64_t end = dst + (mode == MENU_REDUCE ? 256*256 : 463*640+608) * 4;
    const uint64_t limit = (uint64_t)XBOX_CONTIG_BASE + xbox_ContiguousAllocatedBytes();
    const uint8_t *mem = (const uint8_t*)xbox_GetMemoryOffset();
    if (dst < XBOX_CONTIG_BASE || end > limit || (dst & 3)) return 0;
    if (!s_gpu.inline_active) {
        // Publishing at the end of a draw must not hide a write from a
        // subsequent vertex fetch in that same draw.
        uint64_t last = 0;
        for (unsigned i = 0; i < s_gpu.idx_count; ++i)
            if (last < s_gpu.idx[i]) last = s_gpu.idx[i];
        for (unsigned i = 0; i < NV_VERTEX_ATTRS; ++i) {
            const VertexAttr *a = &s_gpu.attr[i];
            if (!a->size || !a->stride || !a->offset) continue;
            if (a->offset < end && a->offset + last * a->stride + 16 > dst) return 0;
        }
    }
    if (mode != MENU_DIFFUSE) {
        const uint64_t src = t->offset;
        const uint64_t last = src + t->width * t->height * (projective ? 1 : 4);
        if (src < XBOX_CONTIG_BASE || last > limit || (src < end && dst < last)) return 0;
    }
    if (projective) {
        const uint64_t z = (uintptr_t)zeta - (uintptr_t)mem;
        if (z < XBOX_CONTIG_BASE || z > limit || end - dst > limit - z || (z < end && dst < z + (end - dst)))
            return 0;
    }
    // A reward layer can follow queued gameplay draws. Publish those first,
    // before reading either the source texture or the destination for blending.
    forest_flush();
    if (!surface_begin_batch(mem)) return 0;
    menu.mode = mode;
    menu.glow = mode == MENU_ADD;
    menu.color = (uint32_t*)s_surface;
    menu.depth = (const uint32_t*)zeta;
    menu.texture = mode == MENU_DIFFUSE ? NULL : mem + t->offset;
    return 1;
}

static void menu_submit(void)
{
    if (!menu.count) return;
    const Texture *t = texture_stage(0);
    const MenuMode mode = menu.glow && menu.count == 6 ? MENU_GLOW : menu.mode;
    if (!forest_menu(mode, menu.vertices, menu.count, menu.texture, t->width, t->height,
                     menu.color, menu.depth)) forest_fail("menu compute");
    s_gpu.tris_drawn += menu.count / 3;
    s_gpu.drawn_offset = s_gpu.color_offset;
    s_gpu.drawn_pitch = s_gpu.pitch;
    ++forest.groups;
    menu.count = 0;
}

static int menu_triangle(const float *a, const float *b, const float *c, uint32_t argb,
                         const float uv[4][3][2], const float *w, const float *z,
                         const float colors[3][4])
{
    const float *xy[] = {a,b,c};
    const int screen_space = menu.mode == MENU_REDUCE || menu.mode == MENU_ADD;
    int ok = uv && (screen_space ? !w && !z && !colors : w && z && colors);
    // Tiny strips cost less to render directly than to synchronize a queue.
    const float area = (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0]);
    if (!menu.count && menu.mode != MENU_PARTICLES && fabsf(area) < 12000.f) {
        // A clipped 512x128 reward strip can start with a thin corner.
        // Draw it immediately on the CPU and keep the larger triangles
        // eligible. The later dispatch reads that updated color surface.
        if ((forest.sample || forest.active) && menu.mode == MENU_BC2 &&
            texture_stage(0)->format_word == 0x07910e29) return 0;
        ok = 0;
    }
    for (unsigned i = 0; ok && i < 3; ++i) {
        ok = isfinite(xy[i][0]) && isfinite(xy[i][1]) &&
             isfinite(uv[0][i][0]) && isfinite(uv[0][i][1]);
        if (screen_space) {
            // These reductions have half-pixel corners and integral source
            // coordinates. Keep arbitrary, subtexel quads on the scalar path.
            const int small = menu.mode == MENU_REDUCE;
            const float x = xy[i][0], y = xy[i][1], u = uv[0][i][0], v = uv[0][i][1];
            ok = ok && (x == (small ? 0.5f : 32.5f) || x == (small ? 256.5f : 608.5f)) &&
                 (y == (small ? 0.5f : 16.5f) || y == (small ? 256.5f : 464.5f)) &&
                 u >= 0 && u <= (small ? 640 : 256) && u == floorf(u) &&
                 v >= 0 && v <= (small ? 480 : 256) && v == floorf(v);
        } else {
            ok = ok && isfinite(w[i]) && w[i] > 0 && z[i] >= 0 && z[i] <= 16777215.f;
        }
    }
    if (!ok) {
        menu_submit();
        menu.mode = MENU_NONE;
        return 0;
    }
    if (area == 0) return 1;
    if (menu.glow && !menu_glow_triangle(a,b,c,uv)) menu.glow = 0;
    if (menu.count == sizeof(menu.vertices)/sizeof(menu.vertices[0])) menu_submit();
    for (unsigned i = 0; i < 3; ++i) {
        PgraphProjectiveVertex *v = &menu.vertices[menu.count++];
        v->position[0] = xy[i][0];
        v->position[1] = xy[i][1];
        v->position[2] = screen_space ? 0 : z[i];
        v->position[3] = screen_space ? 1 : w[i];
        memcpy(v->uv, uv[0][i], sizeof(v->uv));
        if (screen_space) nv2a_rc_unpack(argb, v->diffuse);
        else memcpy(v->diffuse, colors[i], sizeof(v->diffuse));
    }
    return 1;
}

static void menu_end(void)
{
    if (!menu.mode) return;
    if (menu.count) {
        menu_submit();
        ++forest.draws;
    }
    menu.mode = MENU_NONE;
}
#endif
#endif
