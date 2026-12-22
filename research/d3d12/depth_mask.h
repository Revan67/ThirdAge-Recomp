#ifdef TA_DEPTH_MASK
extern int forest_depth_mask(const void*,const float*,void*);
static unsigned depth_calls[2],depth_checks;
#ifndef TA_STEADY
static uint32_t depth_bits[464][20];
#else
static uint32_t masks[2][464][20];
static uint32_t (*depth_bits)[20];
static const uint8_t *mask_source[2];
static float mask_ceiling[2];
static unsigned reused_masks;
#endif
static int forest_depth_test(const float *a,const float *b,const float *c,
                             const float *z,float area,const uint8_t *zeta) {
    if (!forest.enabled || !forest.active || forest.collecting || !z || !zeta ||
        (forest.paired && !forest_override) || s_gpu.idx_count!=6 ||
        s_gpu.clip_x!=32 || s_gpu.clip_y!=16 || s_gpu.clip_w!=576 || s_gpu.clip_h!=448 ||
        s_gpu.zeta_pitch!=2560 || s_gpu.pitch!=2560 || s_gpu.depth_func!=0x206 ||
        !s_gpu.depth_enabled || !s_gpu.depth_write || s_gpu.depth_clamp ||
        ((s_gpu.depth_range_written&1) && s_gpu.depth_min!=0) ||
        ((s_gpu.depth_range_written&2) && s_gpu.depth_max!=16777215.0f) ||
        !s_gpu.blend_enable || !s_gpu.alpha_enabled || s_gpu.alpha_func!=0x204 ||
        s_gpu.alpha_ref || s_gpu.sample_mask!=1 || !(fabsf(area)>100000)) return 0;
    const Texture *t=texture_stage(0);
    if (!(t->format_word==0x08840c29 || t->format_word==0x07710b29)) return 0;
    const float *v[3]={a,b,c};
    for (int i=0;i<3;i++)
        if (!(v[i][0]>=0 && v[i][0]<=640 && v[i][1]>=0 && v[i][1]<=480 &&
              z[i]>=0 && z[i]<=500000)) return 0;
    float args[12]={a[0],a[1],z[0],area,b[0],b[1],z[1],0,c[0],c[1],z[2],0};
#ifdef TA_STEADY
    // Cleared on every batch. GEQUAL writes can only raise the old Z.
    // No coverage rejection here. Retained pixels use the exact CPU test.
    float limit=fmaxf(z[0],fmaxf(z[1],z[2]));
    unsigned plane=forest.paired && zeta==(uint8_t*)forest.shadow[1][1];
    depth_bits=masks[plane];
    if (mask_source[plane]==zeta && limit<=mask_ceiling[plane]) {
        ++reused_masks;
    } else {
        mask_ceiling[plane]=limit;
        // Coordinates <=640, |area|>100000, Z<=500000. Allow rounding
        // in the edge functions, interpolation and integer conversion.
        args[7]=limit+32.0f;
        if (!forest_depth_mask(zeta,args,depth_bits)) forest_fail("depth dispatch");
        mask_source[plane]=zeta;
    }
#else
    if (!forest_depth_mask(zeta,args,depth_bits)) forest_fail("depth dispatch");
#endif
    ++depth_calls[t->color==0xb];
    return 1;
}
#endif
