// Color-only overlays. Eligibility comes from the active combiner, never
// from the previous format left in a disabled texture slot.
static unsigned fx_mode, fx_source;
static uint8_t scale_image[640*480*4];
extern int forest_scale_alpha(const PgraphProjectiveVertex*,unsigned,uint32_t*,const uint8_t*);
extern int forest_diffuse_depth(const PgraphProjectiveVertex*,unsigned,uint32_t*,uint32_t*);
static uint8_t fx_image[256*256*4];
static int fx_verify,fx_append;
extern int forest_color_only(const PgraphProjectiveVertex*,unsigned,unsigned,uint32_t*,const uint8_t*);

static unsigned fx_profile(int projective) {
    const Nv2aCombiner *p=&s_gpu.combiner;
    // Nonprojective screen effects use point sampling; the scalar path
    // only enables alpha testing for perspective-correct vertices.
    if(!projective && forest.enabled && forest.active && forest.sample && !forest.paired &&
       s_gpu.sample_mask==1 && s_gpu.combiner_ready && nv2a_rc_is_double_modulate(p) &&
       s_gpu.transform_mode==4 && s_gpu.blend_enable && s_gpu.blend_equation==NV097_BLEND_FUNC_ADD &&
       s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA && s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA &&
       !s_gpu.depth_write && s_gpu.depth_func==0x207 && !s_gpu.color_write_disabled &&
       surface_bpp()==4 && s_gpu.pitch==2560 && s_gpu.clip_x==32 && s_gpu.clip_y==16 &&
       s_gpu.clip_w==576 && s_gpu.clip_h==448){
        const Texture *t=texture_stage(0);
        uint64_t src=t->offset,dst=dma_resolve(s_gpu.color_offset);
        uint64_t end=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
        if(t->valid && t->control==0x4003ffc0 && t->addr_u==3 && t->addr_v==3 &&
           src>=XBOX_CONTIG_BASE && src+sizeof(fx_image)<=end &&
           (src+sizeof(fx_image)<=dst || dst+2560*464<=src)){
            if(t->format_word==0x00011e29 && t->width==256 && t->height==256 &&
               t->pitch==1024 && s_gpu.idx_count==64 && s_gpu.alpha_enabled &&
               s_gpu.alpha_func==0x204 && s_gpu.alpha_ref==2)return 8;
            if(t->format_word==0x00011f29 && t->width==512 && t->height==512 &&
               t->pitch==512 && s_gpu.idx_count==4 && !s_gpu.alpha_enabled)return 10;
        }
    }
    // The outpost level-up strip multiplies diffuse by one in CD instead
    // of AB. Texture sampling is disabled even if a descriptor is left.
    const int rewardStrip=forest.outpost && projective==1 && s_gpu.inline_active &&
        s_gpu.prim==NV_PRIM_TRIANGLE_STRIP && (s_gpu.idx_count==35 || s_gpu.idx_count==67) &&
        s_gpu.transform_mode==4 && p->rgb_in[0]==0x2004 && !s_gpu.stencil_enabled &&
        s_gpu.blend_dfactor==NV097_BLEND_ONE;
    if(!forest.enabled || !forest.active || (!forest.sample && !rewardStrip) || forest.paired ||
       !s_gpu.idx_count || s_gpu.idx_count>1024 || s_gpu.sample_mask ||
       !s_gpu.combiner_ready || !p->configured || p->control!=1 || p->shader ||
       p->rgb_out[0]!=0xc00 || p->alpha_out[0]!=0xc00 ||
       p->alpha_in[0]!=0x2014 || p->final[0]!=12 || p->final[1]!=0x1c80 ||
       !s_gpu.blend_enable || s_gpu.blend_equation!=NV097_BLEND_FUNC_ADD ||
       s_gpu.blend_sfactor!=NV097_BLEND_SRC_ALPHA ||
       s_gpu.depth_func!=0x207 || s_gpu.depth_write || s_gpu.depth_clamp ||
       s_gpu.color_write_disabled || surface_bpp()!=4 || s_gpu.pitch!=2560 ||
       s_gpu.clip_x!=32 || s_gpu.clip_y!=16 || s_gpu.clip_w!=576 || s_gpu.clip_h!=448 ||
       (s_gpu.depth_range_written&1 && s_gpu.depth_min!=0) ||
       (s_gpu.depth_range_written&2 && s_gpu.depth_max!=16777215.f)) return 0;
    if(s_gpu.alpha_enabled){
        if(projective && s_gpu.idx_count==4 && p->rgb_in[0]==0x04200000 &&
           s_gpu.transform_mode==6 && s_gpu.shade_mode==0x1d01 && s_gpu.depth_enabled &&
           s_gpu.alpha_func==0x206 && s_gpu.alpha_ref==2 &&
           s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA)return 6;
        return 0;
    }
    if(!projective && s_gpu.idx_count==4 && p->rgb_in[0]==0x04200000 &&
       s_gpu.transform_mode==4 && s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA)return 2;
    if(!projective && p->rgb_in[0]==0x2004 && s_gpu.transform_mode==4)
        return s_gpu.blend_dfactor==NV097_BLEND_ONE ? 1 :
               s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA ? 2 : 0;
    if(rewardStrip && s_gpu.shade_mode==0x1d01 && s_gpu.depth_enabled)return 3;
    if(projective && p->rgb_in[0]==0x04200000 && (s_gpu.transform_mode==6 ||
        (s_gpu.transform_mode==4 && s_gpu.idx_count<=67)) &&
       s_gpu.shade_mode==0x1d01 && s_gpu.depth_enabled)
        return s_gpu.blend_dfactor==NV097_BLEND_ONE ? 3 :
               s_gpu.blend_dfactor==NV097_BLEND_ONE_MINUS_SRC_ALPHA ? 4 : 0;
    return 0;
}

extern int forest_feedback(const PgraphProjectiveVertex*,unsigned,uint32_t*);
static unsigned fx_saved_offset,fx_saved_pitch;
static uint8_t* fx_saved_z;
static int feedback_profile(int projective,unsigned dst){
    const Texture *t=texture_stage(0);
    if(projective || !forest.enabled || !forest.active || !forest.sample || forest.paired ||
       s_gpu.idx_count!=4 || s_gpu.transform_mode!=4 || s_gpu.blend_enable ||
       s_gpu.alpha_enabled || s_gpu.depth_write || s_gpu.depth_func!=0x207 ||
       s_gpu.color_write_disabled || s_gpu.pitch!=1024 || surface_bpp()!=4 ||
       s_gpu.clip_x || s_gpu.clip_y || s_gpu.clip_w!=256 || s_gpu.clip_h!=256 ||
       dst<XBOX_CONTIG_BASE || (uint64_t)dst+256*1024>(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes() ||
       !s_gpu.combiner_ready || t->format_word!=0x00011e29 || t->offset!=dst ||
       t->width!=256 || t->height!=256 || t->pitch!=1024)return 0;
    if(!s_gpu.sample_mask)return !s_gpu.combiner.shader && s_gpu.combiner.rgb_in[0]==0x2004;
    return s_gpu.sample_mask==1 && t->valid && t->addr_u==3 && t->addr_v==3 &&
        nv2a_rc_is_double_modulate(&s_gpu.combiner);
}

static int feedback_triangle(const float *a,const float *b,const float *c,
                             const float uv[4][3][2],uint32_t color){
    int clear=!s_gpu.sample_mask;
    if(!uv || color!=(clear?0u:0xff7f7f7fu))return 0;
    int upper=a[1]!=b[1];
    float x=a[0],y=upper?b[1]:a[1],n=b[0]-x;
    // First level samples (2*x-3,2*y-3). Only y=3 can read the
    // same scan line; x=2 reads outside, x>=3 reads self or later.
    // The second triangle cannot read inside the first half. The
    // next level samples a disjoint earlier rectangle.
    if(clear ? !(x==131 && y==3 && n==66) :
       !((x==2 && y==2 && n==128) || (x==132 && y==4 && n==64)))return 0;
    const float* xy[3]={a,b,c};
    float start=n==64?2:0;
    for(int i=0;i<3;i++){
        float dx=(i==1 || (upper && i==2))?n:0;
        float dy=(i==2 || (upper && i==0))?n:0;
        if(xy[i][0]!=x+dx || xy[i][1]!=y+dy ||
           (!clear && (uv[0][i][0]!=start+2*dx || uv[0][i][1]!=start+2*dy)))return 0;
    }
    PgraphProjectiveVertex* v=forest.vertices+forest.draw.vertex_count;
    memset(v,0,3*sizeof(*v));
    v->position[0]=x;v->position[1]=y;v->position[2]=n;v->position[3]=(float)upper;
    v->uv[0]=v->uv[1]=start;v->diffuse[0]=clear?0:1;
    forest.draw.vertex_count+=3;
    return 1;
}
extern int forest_ping(const PgraphProjectiveVertex*,unsigned,uint32_t*,const uint8_t*);
static int ping_profile(int projective,unsigned dst){
    const Texture *t=texture_stage(0);
    const uint64_t src=t->offset,end=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    return !projective && forest.enabled && forest.active && (forest.sample || forest.outpost) && !forest.paired &&
        s_gpu.idx_count==4 && s_gpu.transform_mode==4 && s_gpu.blend_enable &&
        s_gpu.blend_equation==NV097_BLEND_FUNC_ADD && s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA &&
        s_gpu.blend_dfactor==NV097_BLEND_ONE && s_gpu.alpha_enabled && !s_gpu.alpha_ref &&
        s_gpu.alpha_func==0x204 && !s_gpu.depth_write && s_gpu.depth_func==0x207 &&
        !s_gpu.color_write_disabled && s_gpu.pitch==1024 && surface_bpp()==4 &&
        !s_gpu.clip_x && !s_gpu.clip_y && s_gpu.clip_w==256 && s_gpu.clip_h==256 &&
        dst>=XBOX_CONTIG_BASE && (uint64_t)dst+sizeof(fx_image)<=end &&
        src>=XBOX_CONTIG_BASE && src+sizeof(fx_image)<=end &&
        (src+sizeof(fx_image)<=dst || (uint64_t)dst+sizeof(fx_image)<=src) &&
        s_gpu.combiner_ready && s_gpu.sample_mask==1 && nv2a_rc_is_double_modulate(&s_gpu.combiner) &&
        t->valid && t->format_word==0x00011229 && t->pitch==1024 && t->width==256 &&
        t->height==256 && t->addr_u==3 && t->addr_v==3 && t->control==0x4003ffc0;
}
// Match the active stage and depth operation. A disabled texture can
// retain a stale P8 descriptor from an earlier camera pass.
static unsigned combat_surface(int projective,unsigned dst,const uint8_t *zeta){
    const Texture *t=texture_stage(0);
    const Nv2aCombiner *p=&s_gpu.combiner;
    const uint64_t src=t->offset,end=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    // The outpost uses the same alpha reduction and additive composite
    // as combat. Leave the untextured projective path under its own gate.
    if(!forest.enabled || !forest.active || (!forest.sample && (!forest.outpost || projective)) || forest.paired ||
       !s_gpu.combiner_ready || !s_gpu.depth_enabled || s_gpu.depth_clamp ||
       s_gpu.color_write_disabled || surface_bpp()!=4 || dst<XBOX_CONTIG_BASE ||
       s_gpu.shade_mode!=0x1d01 || s_gpu.blend_equation!=NV097_BLEND_FUNC_ADD)return 0;
    int full=s_gpu.pitch==2560 && s_gpu.clip_x==32 && s_gpu.clip_y==16 &&
        s_gpu.clip_w==576 && s_gpu.clip_h==448 && (uint64_t)dst+464*2560<=end;
    if(projective){
        uintptr_t color=(uintptr_t)xbox_GetMemoryOffset()+dst,z=(uintptr_t)zeta;
        return full && zeta && (z+464*2560<=color || color+464*2560<=z) &&
            s_gpu.zeta_pitch==2560 && s_gpu.transform_mode==6 &&
            (s_gpu.idx_count==4096 || s_gpu.idx_count==348) &&
            !s_gpu.blend_enable && s_gpu.depth_write && s_gpu.depth_func==0x206 &&
            s_gpu.alpha_enabled && s_gpu.alpha_func==0x204 && !s_gpu.alpha_ref &&
            !s_gpu.sample_mask && !p->shader && p->control==1 &&
            p->rgb_in[0]==0x2004 && p->alpha_in[0]==0x2014 &&
            p->rgb_out[0]==0xc00 && p->alpha_out[0]==0xc00 &&
            p->final[0]==12 && p->final[1]==0x1c80 ? 16:0;
    }
    if(s_gpu.idx_count!=4 || s_gpu.transform_mode!=4 || !s_gpu.blend_enable ||
       s_gpu.alpha_enabled || s_gpu.depth_write || s_gpu.depth_func!=0x207 ||
       s_gpu.sample_mask!=1 || !nv2a_rc_is_double_modulate(p) || !t->valid ||
       t->format_word!=0x00011229 || t->control!=0x4003ffc0 || t->addr_u!=3 ||
       t->addr_v!=3 || src<XBOX_CONTIG_BASE)return 0;
    if(full && t->width==256 && t->height==256 && t->pitch==1024 &&
       src+sizeof(fx_image)<=end && (src+sizeof(fx_image)<=dst || (uint64_t)dst+464*2560<=src) &&
       s_gpu.blend_sfactor==NV097_BLEND_SRC_ALPHA && s_gpu.blend_dfactor==NV097_BLEND_ONE)return 15;
    if(!s_gpu.clip_x && !s_gpu.clip_y && s_gpu.clip_w==256 && s_gpu.clip_h==256 &&
       s_gpu.pitch==1024 && t->width==640 && t->height==480 && t->pitch==2560 &&
       src+sizeof(scale_image)<=end && (uint64_t)dst+sizeof(fx_image)<=end &&
       (src+sizeof(scale_image)<=dst || (uint64_t)dst+sizeof(fx_image)<=src) &&
       s_gpu.blend_sfactor==NV097_BLEND_ZERO && s_gpu.blend_dfactor==NV097_BLEND_SRC_ALPHA)return 14;
    return 0;
}
static int fx_begin(int projective,uint8_t *zeta) {
    unsigned target=dma_resolve(s_gpu.color_offset);
    unsigned surface=combat_surface(projective,target,zeta);
    unsigned small=surface==14?14:ping_profile(projective,target)?13:feedback_profile(projective,target)?12:0;
    if(small){
        if(fx_mode!=small || (small>=13 && fx_source!=texture_stage(0)->offset) || forest.offset!=target || forest.draw.vertex_count>42)forest_flush();
        if(!surface_begin_batch((uint8_t*)xbox_GetMemoryOffset())){forest_flush();return 0;}
        if(!fx_mode){
            fx_saved_offset=forest.offset;fx_saved_pitch=forest.pitch;fx_saved_z=forest.zeta;
            forest.offset=target;forest.pitch=1024;forest.zeta=NULL;
            fx_mode=small;
            fx_source=small>=13?texture_stage(0)->offset:0;
            if(small==14)memcpy(scale_image,(uint8_t*)xbox_GetMemoryOffset()+fx_source,sizeof(scale_image));
            else if(fx_source)memcpy(fx_image,(uint8_t*)xbox_GetMemoryOffset()+fx_source,sizeof(fx_image));
            fx_verify=0;forest.draw.vertex_count=0;
        }
        forest.collecting=1;forest.first=forest.draw.vertex_count;
        return 1;
    }
    unsigned mode=surface?surface:fx_profile(projective),dst=dma_resolve(s_gpu.color_offset);
    unsigned src=mode>=8 && mode!=16?texture_stage(0)->offset:0;
    if(fx_mode && (fx_source!=src || fx_mode!=mode || dst!=forest.offset || forest.batches>=512 ||
       forest.draw.vertex_count>32000 || zeta!=forest.zeta)) forest_flush();
    if(!mode) return 0;
    // Diffuse-only projective overlays consume no texture or depth.
    // Keep their original order in a compatible pending alpha dispatch.
    if(!fx_mode && (mode==4 || mode==6) && forest.batches && !screen.mode &&
       (battle_kind==13 || battle_kind==14 || battle_kind==16) &&
       forest.blend==2 && dst==forest.offset && zeta==forest.zeta &&
       forest.batches<512 && forest.materials<23 && forest.draw.vertex_count<25000 &&
       surface_begin_batch((uint8_t*)xbox_GetMemoryOffset())){
        unsigned slot=forest.materials++;
        PgraphProjectiveDraw m=forest.draw;
        m.texture_width=m.texture_height=m.texture_bytes=0;
        m.depth_func=7; m.depth_write=0; m.filter_linear=0; m.alpha_ref=mode;
        forest.states[slot]=m; forest.textures[slot]=forest.copies[slot];
        forest.biases[slot]=0; forest.slots[forest.batches]=slot;
#ifdef TA_BATCH_LOCAL
        materialSource[slot]=forest.copies[slot];materialSize[slot]=0;
#endif
        fx_append=1;fx_mode=mode;fx_source=0;fx_verify=battle_check;
        forest.first=forest.draw.vertex_count;forest.collecting=1;
        return 1;
    }
    if(!fx_mode && (forest.batches || screen.mode)) forest_flush();
    if(!surface_begin_batch((uint8_t*)xbox_GetMemoryOffset())) { if(fx_mode) forest_flush(); return 0; }
    if(!forest.batches){
        fx_mode=mode;
        fx_source=src;
        if(src)memcpy(fx_image,(uint8_t*)xbox_GetMemoryOffset()+src,sizeof(fx_image));
        forest.draw.vertex_count=0;
        forest.offset=dst;
        forest.pitch=s_gpu.pitch;
        forest.zeta=zeta;
        forest.horse=0;
        fx_verify=0;
    }
    forest.first=forest.draw.vertex_count;
    forest.collecting=1;
    return 1;
}

static void fx_publish(void) {
    uint32_t *dst=(uint32_t*)((uint8_t*)xbox_GetMemoryOffset()+forest.offset);
    unsigned count=forest.draw.vertex_count;
    if(fx_mode==12 || fx_mode==13 || fx_mode==14){
        if(count && fx_mode==14 && !forest_scale_alpha(forest.vertices,count,fx_verify?battle_copy[0]:dst,scale_image))
            forest_fail("scale alpha compute");
        if(count && fx_mode==13 && !forest_ping(forest.vertices,count,fx_verify?battle_copy[0]:dst,fx_image))
            forest_fail("ping compute");
        if(count && fx_mode==12 && !forest_feedback(forest.vertices,count,fx_verify?battle_copy[0]:dst))
            forest_fail("feedback compute");
        if(fx_verify && count){
            unsigned diff=0;
            for(unsigned i=0;i<65536;i++)diff+=dst[i]!=battle_copy[0][i];
            fprintf(stderr,fx_mode==14?"[scale-check] %u %u %u\n":fx_mode==13?"[ping-check] %u %u %u\n":"[feedback-check] %u %u %u\n",forest.flips,count/3,diff);
        }else if(count){
            s_gpu.tris_drawn+=count/3;s_gpu.drawn_offset=s_gpu.color_offset;s_gpu.drawn_pitch=1024;
        }
        forest.offset=fx_saved_offset;forest.pitch=fx_saved_pitch;forest.zeta=fx_saved_z;
        forest.batches=fx_mode=forest.collecting=0;
        return;
    }
    if(count && fx_mode==16){
        uint32_t *z=(uint32_t*)forest.zeta;
        if(!forest_diffuse_depth(forest.vertices,count,fx_verify?battle_copy[0]:dst,fx_verify?battle_copy[1]:z))
            forest_fail("diffuse depth compute");
        if(fx_verify){
            unsigned zd=0,sd=0;
            for(unsigned y=16;y<464;y++)for(unsigned x=32;x<608;x++){
                unsigned i=y*640+x,d=z[i]^battle_copy[1][i];
                zd+=(d>>8)!=0;sd+=(d&255)!=0;
            }
            fprintf(stderr,"[diffuse-z] %u %u %u\n",forest.flips,zd,sd);
        }
    }else if(count && !forest_color_only(forest.vertices,count,fx_mode,fx_verify?battle_copy[0]:dst,fx_source?fx_image:NULL))
        forest_fail("color-only compute");
    if(fx_verify && count){
        unsigned diff=0,peak=0;
        for(unsigned y=16;y<464;y++) for(unsigned x=32;x<608;x++){
            unsigned i=y*640+x,a=dst[i],b=battle_copy[0][i];
            diff+=a!=b;
            for(unsigned k=0;k<32;k+=8){
                unsigned delta=abs((int)((a>>k)&255)-(int)((b>>k)&255));
                if(delta>peak)peak=delta;
            }
        }
        fprintf(stderr,"[color-only] %u %u %u %u %u\n",forest.flips,fx_mode,count/3,diff,peak);
    }else if(count){
        s_gpu.tris_drawn+=count/3;
        s_gpu.drawn_offset=s_gpu.color_offset;
        s_gpu.drawn_pitch=s_gpu.pitch;
    }
    forest.draws+=forest.batches;
    if(count) ++forest.groups;
    forest.batches=fx_mode=0;
    forest.collecting=0;
}
