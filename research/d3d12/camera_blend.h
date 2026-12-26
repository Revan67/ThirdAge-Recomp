// Only the captured stage-zero P8 profile. Context 0, length 256.
static const uint32_t *camera_palette(const Texture *t){
    if(t!=texture_stage(0) || !s_tex_set[8] || (s_tex_reg[8]&63u)) return NULL;
    uint64_t pal=dma_resolve(s_tex_reg[8]&~63u);
    uint64_t limit=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    if(pal<XBOX_CONTIG_BASE || pal+1024>limit || t->offset<XBOX_CONTIG_BASE ||
       (uint64_t)t->offset+16384>limit) return NULL;
    return (const uint32_t*)((uintptr_t)xbox_GetMemoryOffset()+pal);
}
static unsigned camera_profile(const Texture* t){
    const Nv2aCombiner* p=&s_gpu.combiner;
    int quad=0;
#ifdef TA_COMBAT_EFFECTS
    quad=s_gpu.idx_count==4 && t->format_word==0x08840c29 &&
         s_gpu.transform_mode==4 && t->addr_u==1 && t->addr_v==1;
#endif
    if((s_gpu.idx_count!=6 && !quad) || !s_gpu.blend_enable || s_gpu.depth_clamp ||
       (t->filter&0x0fff0000)!=0x02060000 || t->control!=0x4003ffc0 ||
       !p->configured || p->control!=1 || p->shader!=1 ||
       p->rgb_out[0]!=0xc00 || p->alpha_in[0]!=0x18140000 ||
       p->final[0]!=12 || p->final[1]!=0x1c80) return 0;
    if(t->format_word==0x07710b29 && t->width==128 && t->height==128 &&
       p->rgb_in[0]==0x08200000 && p->alpha_out[0]==0xc00 && camera_palette(t)) return 10;
#ifndef TA_CAMERA_P8_ONLY
    if(t->format_word==0x08840c29 && t->width==256 && t->height==256 &&
       p->rgb_in[0]==0x08040000 && p->alpha_out[0]==0x10c00) return 11;
#endif
    return 0;
}
static void expand_camera(uint8_t *dst,const uint8_t *src,const uint32_t *pal){
    // Deinterleave Morton indices independently of the scalar sampler.
    for(unsigned i=0;i<16384;i++){
        unsigned x=0,y=0;
        for(unsigned bit=0;bit<7;bit++){
            x|=((i>>(2*bit))&1)<<bit;
            y|=((i>>(2*bit+1))&1)<<bit;
        }
        memcpy(dst+4*(128*y+x),pal+src[i],4);
    }
}

static const uint8_t *camera_image(const uint8_t *src,const uint32_t *pal){
    static uint8_t indices[16384],image[65536];
    static uint32_t palette[256];
    static int valid;
    if(!valid || memcmp(indices,src,sizeof(indices)) || memcmp(palette,pal,sizeof(palette))){
        memcpy(indices,src,sizeof(indices));
        memcpy(palette,pal,sizeof(palette));
        expand_camera(image,indices,palette);
        valid=1;
    }
    return image;
}
