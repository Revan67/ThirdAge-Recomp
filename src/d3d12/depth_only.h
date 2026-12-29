#ifndef THIRDAGE_DEPTH_ONLY_H
#define THIRDAGE_DEPTH_ONLY_H

// The guest draws clip shapes with color disabled, then uses the resulting
// depth for the visible content. Partial channel masks remain experimental.
static uint32_t depth_only_disabled_channels(uint32_t param, int partial_masks)
{
    const uint32_t enabled = nv2a_color_write_mask(param);
    return partial_masks || !enabled ? ~enabled : 0;
}

extern int forest_depth_only(const PgraphProjectiveVertex*, unsigned,
                             uint32_t*, unsigned, unsigned);

// Separate from material batching: UI can precede the first forest draw.
// A submission never spans a guest draw or changes the visible framebuffer.
static struct {
    uint32_t *target;
    unsigned count;
    PgraphProjectiveVertex vertices[3 * 256];
} depth_only;

static int depth_only_eligible(void)
{
    return s_gpu.color_write_disabled == UINT32_MAX &&
        FOREST_OPTION(TA_D3D12) && !FOREST_OPTION(TA_PAIR) &&
        s_gpu.depth_enabled && s_gpu.depth_write &&
        (!s_gpu.alpha_enabled || s_gpu.alpha_func == 0x207) && !s_gpu.stencil_enabled &&
        s_gpu.depth_func >= 0x200 && s_gpu.depth_func <= 0x207 &&
        (s_gpu.format & 0xff0u) == 0x120u && s_gpu.zeta_pitch == 2560 &&
        s_gpu.clip_x == 32 && s_gpu.clip_y == 16 && s_gpu.clip_w == 576 && s_gpu.clip_h == 448 &&
        (!(s_gpu.depth_range_written & 1) || s_gpu.depth_min == 0) &&
        (!(s_gpu.depth_range_written & 2) || s_gpu.depth_max == 16777215.f);
}

static int depth_only_begin(int projective, uint8_t *zeta)
{
    if (s_gpu.color_write_disabled != UINT32_MAX) return 0;

    // All zero-color draws bypass the color collectors, even when software
    // must evaluate an alpha test or a nonstandard depth surface.
    forest_flush();
    // zeta_surface validated the pitched span, including the final partial row.
    if (projective && zeta && depth_only_eligible())
        depth_only.target = (uint32_t*)zeta;
    return 1;
}

static void depth_only_submit(void)
{
    if (!depth_only.count) return;
    if (!forest_depth_only(depth_only.vertices, depth_only.count, depth_only.target,
                           s_gpu.depth_func, s_gpu.depth_clamp))
        forest_fail("depth-only compute");
    static unsigned reported;
    if (!reported) {
        reported = 1;
        fprintf(stderr, "[D3D12] depth-only triangles=%u func=%03x\n",
                depth_only.count / 3, s_gpu.depth_func);
    }
    s_gpu.tris_drawn += depth_only.count / 3;
    ++forest.groups;
    depth_only.count = 0;
}

static void depth_only_triangle(const float *a, const float *b, const float *c,
                                const float *z, uint8_t *target)
{
    if (!z || target != (uint8_t*)depth_only.target)
        forest_fail("depth-only target changed");
    if (depth_only.count == sizeof(depth_only.vertices) / sizeof(depth_only.vertices[0]))
        depth_only_submit();
    const float *xy[] = {a,b,c};
    for (unsigned i = 0; i < 3; ++i) {
        float *position = depth_only.vertices[depth_only.count++].position;
        position[0] = xy[i][0];
        position[1] = xy[i][1];
        position[2] = z[i];
        position[3] = 1.f; // Already divided and snapped by raster_clipped.
    }
}

static void depth_only_end(void)
{
    if (!depth_only.target) return;
    depth_only_submit();
    ++forest.draws;
    depth_only.target = NULL;
}
#endif
