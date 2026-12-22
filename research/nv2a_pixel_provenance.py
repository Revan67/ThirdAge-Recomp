"""Sparse native framebuffer provenance overlay for character-draw attribution."""

TRACE = br"""
enum { TA_PIXEL_STEP = 16, TA_PIXEL_ROWS = 48, TA_PIXEL_COLS = 64 };
typedef struct TaPixelWrite {
    uint64_t hash;
    uint32_t batch, count, primitive, route, texture, format, source;
    uint16_t indices[3];
    uint8_t sample_mask, uv_type, uv_size;
} TaPixelWrite;
typedef struct TaPixelSurface {
    uint32_t offset;
    TaPixelWrite pixels[TA_PIXEL_ROWS][TA_PIXEL_COLS];
    TaPixelWrite opaque[TA_PIXEL_ROWS][TA_PIXEL_COLS];
} TaPixelSurface;
static TaPixelSurface ta_pixel_surfaces[4];
static unsigned ta_pixel_evict, ta_pixel_batch, ta_pixel_route;
static uint64_t ta_pixel_hash;
static uint16_t ta_pixel_indices[3];
static int ta_pixel_enabled;

static TaPixelSurface *ta_pixel_surface(uint32_t offset)
{
    if (!offset) return NULL;
    for (unsigned i = 0; i < 4; ++i)
        if (ta_pixel_surfaces[i].offset == offset) return &ta_pixel_surfaces[i];
    TaPixelSurface *surface = &ta_pixel_surfaces[ta_pixel_evict++ % 4];
    memset(surface, 0, sizeof(*surface));
    surface->offset = offset;
    return surface;
}

static void ta_pixel_clear(uint32_t x0, uint32_t x1, uint32_t y0, uint32_t y1)
{
    if (!ta_pixel_enabled) return;
    TaPixelSurface *surface = ta_pixel_surface(s_gpu.color_offset);
    if (!surface) return;
    for (unsigned row = 0; row < TA_PIXEL_ROWS; ++row) {
        unsigned y = row * TA_PIXEL_STEP;
        if (y < y0 || y > y1) continue;
        for (unsigned col = 0; col < TA_PIXEL_COLS; ++col) {
            unsigned x = col * TA_PIXEL_STEP;
            if (x >= x0 && x <= x1) {
                surface->pixels[row][col].batch = 0;
                surface->opaque[row][col].batch = 0;
            }
        }
    }
}

static void ta_pixel_dump(const char *image)
{
    if (!ta_pixel_enabled) return;
    uint32_t offset = s_gpu.drawn_offset ? s_gpu.drawn_offset : s_gpu.color_offset;
    TaPixelSurface *surface = ta_pixel_surface(offset);
    if (!surface) return;
    char path[560];
    snprintf(path, sizeof(path), "%s.pixels.csv", image);
    FILE *file = fopen(path, "w");
    if (!file) return;
    fputs("layer,x,y,batch,index_hash,count,primitive,route,texture,format,source,i0,i1,i2,stages,uv_type,uv_size\n", file);
    for (unsigned layer = 0; layer < 2; ++layer)
    for (unsigned row = 0; row < TA_PIXEL_ROWS; ++row) {
        for (unsigned col = 0; col < TA_PIXEL_COLS; ++col) {
            TaPixelWrite *pixel = layer ? &surface->opaque[row][col] : &surface->pixels[row][col];
            unsigned x = col * TA_PIXEL_STEP, y = row * TA_PIXEL_STEP;
            if (!pixel->batch || x < s_gpu.clip_x || y < s_gpu.clip_y ||
                x >= s_gpu.clip_x + s_gpu.clip_w || y >= s_gpu.clip_y + s_gpu.clip_h)
                continue;
            fprintf(file, "%s,%u,%u,%u,%016llx,%u,%u,%u,%08x,%02x,%08x,%u,%u,%u,%u,%u,%u\n",
                    layer ? "opaque-source" : "last", x - s_gpu.clip_x, y - s_gpu.clip_y, pixel->batch,
                    (unsigned long long)pixel->hash, pixel->count, pixel->primitive, pixel->route,
                    pixel->texture, pixel->format, pixel->source,
                    pixel->indices[0], pixel->indices[1], pixel->indices[2],
                    pixel->sample_mask, pixel->uv_type, pixel->uv_size);
        }
    }
    fclose(file);
}
"""

RECORD = br"""
static void ta_pixel_record(int x, int y, uint32_t color)
{
    if (ta_pixel_enabled && !(x & (TA_PIXEL_STEP - 1)) && !(y & (TA_PIXEL_STEP - 1)) &&
        (unsigned)x < TA_PIXEL_COLS * TA_PIXEL_STEP && (unsigned)y < TA_PIXEL_ROWS * TA_PIXEL_STEP) {
        TaPixelSurface *surface = ta_pixel_surface(s_gpu.color_offset);
        if (surface) {
            if (!ta_pixel_hash) {
                ta_pixel_hash = UINT64_C(14695981039346656037);
                for (unsigned i = 0; i < s_gpu.idx_count; ++i)
                    ta_pixel_hash = (ta_pixel_hash ^ s_gpu.idx[i]) * UINT64_C(1099511628211);
            }
            TaPixelWrite *pixel = &surface->pixels[y / TA_PIXEL_STEP][x / TA_PIXEL_STEP];
            *pixel = (TaPixelWrite){
                ta_pixel_hash, ta_pixel_batch, s_gpu.idx_count, s_gpu.prim, ta_pixel_route,
                s_gpu.tex.offset, s_gpu.tex.color, color,
                {ta_pixel_indices[0], ta_pixel_indices[1], ta_pixel_indices[2]},
                (uint8_t)s_gpu.sample_mask, (uint8_t)s_gpu.attr[9].type, (uint8_t)s_gpu.attr[9].size
            };
            if ((color >> 24) == 255)
                surface->opaque[y / TA_PIXEL_STEP][x / TA_PIXEL_STEP] = *pixel;
        }
    }
}
"""


def instrument_pixels(raw):
    raw = raw.replace(b"\r\n", b"\n")
    edits = (
        (b"static void dump_surface_bmp(void)\n{", TRACE + b"\nstatic void dump_surface_bmp(void)\n{"),
        (b"    fclose(f);\n    if (seq == 1)", b"    fclose(f);\n    ta_pixel_dump(path);\n    if (seq == 1)"),
        (b"    for (y = y0; y <= y1; y++) {", b"    ta_pixel_clear(x0, x1, y0, y1);\n    for (y = y0; y <= y1; y++) {"),
        (b"static void put_pixel(uint8_t *mem", RECORD + b"\nstatic void put_pixel(uint8_t *mem"),
        (b"        *p = blend_argb(argb, *p);", b"""        uint32_t blended = blend_argb(argb, *p);
        if (((blended ^ *p) & 0xffffffu) != 0) ta_pixel_record(x, y, argb);
        *p = blended;"""),
        (b"    float p[3][4], uv[4][3][2]={0};", b"""    if (ta_pixel_enabled) {
        ta_pixel_indices[0] = (uint16_t)i0;
        ta_pixel_indices[1] = (uint16_t)i1;
        ta_pixel_indices[2] = (uint16_t)i2;
        ta_pixel_route = projective == 2 ? 3 : projective ? 1 : programmable_position() ? 2 : 0;
    }
    float p[3][4], uv[4][3][2]={0};"""),
        (b"    ++ta_geo_draws;", b"""    ++ta_geo_draws;
    if (!ta_pixel_enabled && getenv("THIRDAGE_PIXEL_PROVENANCE") && ta_draw_capture_ready())
        ta_pixel_enabled = 1;
    ++ta_pixel_batch;
    ta_pixel_hash = 0;"""),
    )
    for previous, replacement in edits:
        if raw.count(previous) != 1:
            raise ValueError(f"Unexpected pixel provenance anchor: {previous!r}")
        raw = raw.replace(previous, replacement)
    return raw
