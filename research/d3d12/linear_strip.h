// Short sequential fixed strips. No cached guest bytes or cross-draw state.
static int linear_strip(LiveVP *s,unsigned base,const __m128 col[4],unsigned *at,unsigned *mixed){
    unsigned n=s_gpu.idx_count,first=s_gpu.idx[0];
    if(n>32 || s_gpu.inline_active || *at+3*(n-2)>524288) return 0;
    const VertexAttr *a=s_gpu.attr,*b=texcoord_attr(),*c=color_attr();
    if(!a->offset || !c->offset || a->type!=2 || a->size!=3 || a->stride!=20 ||
       b->type!=2 || b->size!=2 || b->stride!=20 || (uint64_t)a->offset+12!=b->offset ||
       c->type!=0 || c->size!=4 || c->stride!=4) return 0;
    for(unsigned i=1;i<n;i++) if(s_gpu.idx[i]!=first+i) return 0;
    const uint8_t *mem=(const uint8_t*)xbox_GetMemoryOffset();
    const uint8_t *pos=mem+a->offset+first*20,*color=mem+c->offset+first*4;
    unsigned common=31, mask[32], used=0;
    const Texture *tex=texture_stage(0);
#ifdef TA_STRIP_LOADS
    // The checked float3 + float2 stream has 20 bytes per vertex.
    // One load includes u, but only xyz participate. Keep the original
    // add order and implicit homogeneous coordinate. Avoid publishing
    // positions for trivially rejected strips.
    __m128 positions[32];
    const __m128 offset=_mm_setr_ps(s_gpu.viewport_offset[0],s_gpu.viewport_offset[1],0,0);
#endif
    for(unsigned i=0;i<n;i++){
#ifdef TA_STRIP_LOADS
        __m128 v=_mm_loadu_ps((const float*)(pos+20*i));
        __m128 p=_mm_add_ps(_mm_setzero_ps(),_mm_mul_ps(col[0],_mm_shuffle_ps(v,v,0)));
        p=_mm_add_ps(p,_mm_mul_ps(col[1],_mm_shuffle_ps(v,v,85)));
        p=_mm_add_ps(p,_mm_mul_ps(col[2],_mm_shuffle_ps(v,v,170)));
        p=_mm_add_ps(p,col[3]);
        __m128 w=_mm_shuffle_ps(p,p,255);
        p=_mm_movelh_ps(_mm_add_ps(p,_mm_mul_ps(offset,w)),_mm_movehl_ps(p,p));
        if(_mm_movemask_ps(_mm_cmplt_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),p),
              _mm_castsi128_ps(_mm_set1_epi32(0x7f800000))))!=15) return 0;
        positions[i]=p;
        Nv2aClipVertex h;
        _mm_storeu_ps(h.position,p);
#else
        float in[4];
        memcpy(in,pos+20*i,12);
        in[3]=1;
        Nv2aClipVertex h;
        if(!packed_clip(&h,col,in)) return 0;
#endif
        mask[i]=strip_planes(h.position);
        common&=mask[i];
#ifndef TA_STRIP_LOADS
        memcpy(s->data[base+3*i],h.position,16);
#endif
#ifdef TA_VERIFY_ASYNC
        float raw[4]; Nv2aClipVertex ref;
        const float bounds[]={32,608,16,464};
        if(!fetch_attr(a,first+i,raw) || !nv2a_clip_position(&ref,s_gpu.composite,s_gpu.viewport_offset,raw)
           || memcmp(ref.position,h.position,16)) forest_fail("linear position");
        for(unsigned k=0;k<5;k++)
            if(((mask[i]>>k)&1)!=(nv2a_clip_distance(&ref,k,bounds)<0)) forest_fail("linear plane");
#endif
    }
    if(common) return 1;
    for(unsigned i=0;i+2<n;i++){
        if(mask[i]&mask[i+1]&mask[i+2]) continue;
        *mixed|=mask[i]|mask[i+1]|mask[i+2];
        used|=7u<<i;
        uint16_t *out=s->indices+*at;
        out[0]=(uint16_t)(i+(i&1));
        out[1]=(uint16_t)(i+1-(i&1));
        out[2]=(uint16_t)(i+2);
#ifdef TA_VERIFY_ASYNC
        unsigned tri[3];
        if(!nv2a_primitive_triangle(s_gpu.prim,n,i,tri)) forest_fail("linear triangle");
        for(unsigned k=0;k<3;k++)
            if(s_gpu.idx[tri[k]]!=first+out[k]) forest_fail("linear index");
#endif
        *at+=3;
    }
    for(unsigned i=0;used;i++,used>>=1){
        if(!(used&1)) continue;
        float (*v)[4]=s->data+base+3*i;
#ifdef TA_STRIP_LOADS
        _mm_storeu_ps(v[0],positions[i]);
#endif
        memcpy(v[1],pos+20*i+12,8);
        v[1][0]*=tex->width;
        v[1][1]*=tex->height;
        v[1][2]=v[1][3]=0;
        const uint8_t *q=color+4*i;
#ifdef TA_LEAN_DRAWS
        // Guest BGRA8 to float RGBA, with the same divide as fetch_attr.
        unsigned packed;
        memcpy(&packed,q,4);
        __m128i bytes=_mm_unpacklo_epi8(_mm_cvtsi32_si128((int)packed),_mm_setzero_si128());
        __m128i rgba=_mm_shuffle_epi32(_mm_unpacklo_epi16(bytes,_mm_setzero_si128()),_MM_SHUFFLE(3,0,1,2));
#else
        __m128i rgba=_mm_setr_epi32(q[2],q[1],q[0],q[3]);
#endif
        _mm_storeu_ps(v[2],_mm_div_ps(_mm_cvtepi32_ps(rgba),_mm_set1_ps(255.f)));
#ifdef TA_VERIFY_ASYNC
        float uv[2],diffuse[4];
        if(!fetch_texcoord_stage(first+i,0,uv) || !fetch_attr(c,first+i,diffuse) ||
           memcmp(uv,v[1],8) || memcmp(diffuse,v[2],16)) forest_fail("linear attributes");
#endif
    }
    return 1;
}
