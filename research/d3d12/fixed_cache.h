// The packet consumer processes one draw synchronously. Transform state,
// attribute descriptors and inline storage do not change within that draw.
typedef struct {
    Nv2aClipVertex value;
    uint32_t epoch, index;
} FixedVertexSlot;
static FixedVertexSlot fixed_slots[256];
static uint32_t fixed_epoch;
static int fixed_enabled, fixed_smooth;

#ifdef TA_CHECK_FIXED
static Nv2aClipVertex fixed_expected[3];
static unsigned fixed_pending, fixed_checked, fixed_hits, fixed_misses;
static void fixed_check_original(const Nv2aClipVertex *v,int smooth,int textured) {
    if (!fixed_pending) return;
    if (!textured || smooth!=fixed_smooth || memcmp(v,fixed_expected,sizeof(fixed_expected)))
        forest_fail("fixed cache vertex mismatch");
    fixed_pending=0;
    if (!(++fixed_checked%1000000))
        fprintf(stderr,"[fixed] triangles=%u hits=%u misses=%u flip=%u\n",
                fixed_checked,fixed_hits,fixed_misses,forest.flips);
}
#endif

static void fixed_begin(int projective,uint8_t *zeta) {
    fixed_enabled=0;
    if (projective!=1 || programmable_position() || !s_gpu.combiner_ready ||
        !zeta || !forest.collecting || screen.mode || forest.paired ||
        s_gpu.pitch!=2560 || s_gpu.zeta_pitch!=2560) return;
    if (!s_gpu.inline_active) {
        // Conservative span includes the full target pitch and all attributes.
        uint64_t last=0;
        for (unsigned i=0;i<s_gpu.idx_count;i++)
            if (last<s_gpu.idx[i]) last=s_gpu.idx[i];
        uint64_t color=forest.offset;
        uint64_t depth=(uintptr_t)zeta-(uintptr_t)xbox_GetMemoryOffset();
        for (unsigned i=0;i<NV_VERTEX_ATTRS;i++) {
            const VertexAttr *a=&s_gpu.attr[i];
            if (!a->size || !a->stride || !a->offset) continue;
            uint64_t end=a->offset+last*a->stride+16;
            if ((a->offset<color+480*2560 && end>color) ||
                (a->offset<depth+480*2560 && end>depth)) return;
        }
    }
    if (!++fixed_epoch) { memset(fixed_slots,0,sizeof(fixed_slots)); ++fixed_epoch; }
    fixed_smooth=projective_diffuse_enabled();
    fixed_enabled=1;
}

static int fixed_vertex(unsigned index,Nv2aClipVertex *out) {
    FixedVertexSlot *slot=&fixed_slots[index&255];
    if (slot->epoch==fixed_epoch && slot->index==index) {
#ifdef TA_CHECK_FIXED
        ++fixed_hits;
#endif
        *out=slot->value;
        return 1;
    }
#ifdef TA_CHECK_FIXED
    ++fixed_misses;
#endif
    float input[4];
    memset(out,0,sizeof(*out));
    if (!fetch_attr(&s_gpu.attr[0],index,input) ||
        !nv2a_clip_position(out,s_gpu.composite,s_gpu.viewport_offset,input)) return 0;
    if (fixed_smooth) {
        if (!fetch_attr(color_attr(),index,out->diffuse))
            nv2a_rc_unpack(0xffffffffu,out->diffuse);
        for (unsigned c=0;c<4;c++) out->diffuse[c]=fminf(fmaxf(out->diffuse[c],0),1);
    }
    for (unsigned stage=0;stage<4;stage++)
        if ((s_gpu.sample_mask&(1u<<stage)) && !fetch_texcoord_stage(index,stage,out->uv[stage]))
            return 0;
    slot->epoch=fixed_epoch;
    slot->index=index;
    slot->value=*out;
    return 1;
}

static int fixed_triangle(unsigned a,unsigned b,unsigned c,uint32_t argb,uint8_t *zeta) {
#ifdef TA_CHECK_FIXED
    if (fixed_pending) forest_fail("original fixed vertex missing");
#endif
    if (!forest.collecting) return 0;
    Nv2aClipVertex v[3];
    if (!fixed_vertex(a,v) || !fixed_vertex(b,v+1) || !fixed_vertex(c,v+2)) return 0;
#ifdef TA_CHECK_FIXED
    memcpy(fixed_expected,v,sizeof(v));
    fixed_pending=1;
    return 0; // Original path checks inputs at the clip boundary and draws once.
#else
    raster_clipped(v,argb,fixed_smooth,1,zeta);
    return 1;
#endif
}
static void fixed_end(void) {
#ifdef TA_CHECK_FIXED
    if (fixed_pending) forest_fail("original fixed draw missing");
#endif
    fixed_enabled=0;
}
