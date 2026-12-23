// Specialize the active five-stage program only. Coefficients are dynamic.
static int ay8_program(const Nv2aCombiner *p) {
    static const unsigned rgb[]={0xc8c120e2,0xc9c120cc,0xc8c120cc,0xc1ca20cc,0xccc1c2dc};
    static const unsigned alpha[]={0xd8f130d2,0xd9f130dc,0xd8d130dc,0xd1da30dc,0xdcd1d2dc};
    static const unsigned out[]={0xc00,0xc00,0xc00,0x10c00,0xc00};
    return p->configured && p->control==0x11105 && p->shader==0x421 &&
        p->final[0]==12 && p->final[1]==0x1c80 &&
        !memcmp(p->rgb_in,rgb,sizeof(rgb)) && !memcmp(p->alpha_in,alpha,sizeof(alpha)) &&
        !memcmp(p->rgb_out,out,sizeof(out)) && !memcmp(p->alpha_out,out,sizeof(out));
}
extern int forest_ay8(const uint8_t*,const uint8_t*,const uint8_t*,const uint8_t*,uint32_t*);
static int ay8_pass(const float *a,const float *b,const float *c,float area,
        const float uv[4][3][2],int l,int t,int r,int bottom,unsigned flags,uint32_t *output) {
    if(!uv || !ay8_program(&s_gpu.combiner) || s_gpu.sample_mask!=7 ||
       s_gpu.pitch!=2560 || forest_override || reduction_source || forest.batches ||
       l<0 || t<0 || r>640 || bottom>480 || !isfinite(area)) return 0;
    const uint8_t *mem=(const uint8_t*)xbox_GetMemoryOffset();
    uint64_t limit=(uint64_t)XBOX_CONTIG_BASE+xbox_ContiguousAllocatedBytes();
    uint64_t dst=dma_resolve(s_gpu.color_offset);
    if(dst<XBOX_CONTIG_BASE || dst+480*2560>limit || mem+dst!=s_surface) return 0;
    const uint8_t* planes[3];
    float params[32][4]={{a[0],a[1],b[0],b[1]},{c[0],c[1],area,0},{l,t,r,bottom}};
    memcpy(&params[1][3],&flags,4);
    for(unsigned i=0;i<3;i++){
        const Texture *tex=texture_stage(i);
        unsigned w=i==2?640:320,h=i==2?512:256;
        uint64_t off=tex->offset;
        if(!tex->valid || tex->color!=0x1b || tex->width!=w || tex->height!=h ||
           tex->pitch!=w || tex->addr_u!=3 || tex->addr_v!=3 ||
           off<XBOX_CONTIG_BASE || off+w*h>limit || (off<dst+480*2560 && off+w*h>dst)) return 0;
        planes[i]=mem+off;
        memcpy(params[3+i*2],uv[i],24);
    }
    memcpy(params[9],s_gpu.combiner.constants,160);
    memcpy(params[19],&s_gpu.color_write_disabled,4);
    if(output!=(uint32_t*)s_surface) memcpy(output,s_surface,480*2560);
    if(!forest_ay8((uint8_t*)params,planes[0],planes[1],planes[2],output)) forest_fail("AY8 GPU");
    return 1;
}
