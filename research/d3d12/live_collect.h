#include "live_vp.h"
#ifdef TA_BATCH_LOCAL
#include <emmintrin.h>
static int packed_clip(Nv2aClipVertex *h,const __m128 col[4],const float *v){
    __m128 p=_mm_setzero_ps();
    for(unsigned i=0;i<4;i++)
        p=_mm_add_ps(p,_mm_mul_ps(col[i],_mm_set1_ps(v[i])));
#ifdef TA_STRIP_WORK
    __m128 w=_mm_shuffle_ps(p,p,_MM_SHUFFLE(3,3,3,3));
    __m128 d=_mm_mul_ps(w,_mm_setr_ps(s_gpu.viewport_offset[0],s_gpu.viewport_offset[1],0,0));
    p=_mm_movelh_ps(_mm_add_ps(p,d),_mm_movehl_ps(p,p));
    _mm_storeu_ps(h->position,p);
#else
    _mm_storeu_ps(h->position,p);
    h->position[0]+=s_gpu.viewport_offset[0]*h->position[3];
    h->position[1]+=s_gpu.viewport_offset[1]*h->position[3];
    p=_mm_loadu_ps(h->position);
#endif
    return _mm_movemask_ps(_mm_cmplt_ps(_mm_andnot_ps(_mm_set1_ps(-0.0f),p),
        _mm_castsi128_ps(_mm_set1_epi32(0x7f800000))))==15;
}
#endif
#ifdef TA_STRIP_WORK
static __forceinline unsigned strip_planes(const float *p){
    __m128 w=_mm_set1_ps(p[3]);
    __m128 delta=_mm_sub_ps(_mm_setr_ps(p[0],p[0],p[1],p[1]),
                            _mm_mul_ps(w,_mm_setr_ps(32,608,16,464)));
    __m128 outside=_mm_xor_ps(delta,_mm_setr_ps(0,-0.0f,0,-0.0f));
    return (p[3]-1.e-6f<0) | (_mm_movemask_ps(_mm_cmplt_ps(outside,_mm_setzero_ps()))<<1);
}
#endif
#ifdef TA_LINEAR_STRIP
#include "linear_strip.h"
#endif
LiveVP liveStream;
const unsigned *liveSlots;
unsigned liveFlip;
#ifdef TA_FIXED_GPU
static int compact_empty;
static int fixed_safe(void) {
    if(programmable_position() || !s_gpu.combiner_ready || s_gpu.pitch!=2560 ||
       s_gpu.zeta_pitch!=2560 || s_gpu.clip_x!=32 || s_gpu.clip_y!=16 ||
       s_gpu.clip_w!=576 || s_gpu.clip_h!=448) return 0;
    if(s_gpu.inline_active) return 1;
#ifdef TA_STRIP_WORK
    int proved=vertexProof.safe && vertexProof.color==forest.offset &&
        vertexProof.z==(uintptr_t)forest.zeta-(uintptr_t)xbox_GetMemoryOffset();
#ifndef TA_VERIFY_ASYNC
    if(proved) return 1;
#endif
#endif
    uint64_t last=0;
    for(unsigned i=0;i<s_gpu.idx_count;i++) if(last<s_gpu.idx[i]) last=s_gpu.idx[i];
    uint64_t depth=(uintptr_t)forest.zeta-(uintptr_t)xbox_GetMemoryOffset();
    for(unsigned i=0;i<NV_VERTEX_ATTRS;i++){
        const VertexAttr *a=&s_gpu.attr[i];
        if(!a->size || !a->stride || !a->offset) continue;
        uint64_t end=a->offset+last*a->stride+16;
        if((a->offset<(uint64_t)forest.offset+480*2560 && end>forest.offset) ||
           (a->offset<depth+480*2560 && end>depth)){
#if defined(TA_STRIP_WORK) && defined(TA_VERIFY_ASYNC)
            if(proved) forest_fail("invalid vertex proof");
#endif
            return 0;
        }
    }
    return 1;
}
#endif
static int live_collect(int projective) {
    if(!forest.collecting || screen.mode) return 0;
#ifdef TA_CAMERA_BLEND
    if(forest.states[forest.slots[forest.batches]].alpha_ref>=256){
        liveStream.ranges[forest.batches].count=0;
        if(!forest.batches){
            liveStream.used=liveStream.indexCount=liveStream.draws=0;
            liveSlots=forest.slots;
        }
        return 0;
    }
#endif
    LiveVP *s=&liveStream;
    if(!forest.batches) {
        s->used=s->indexCount=s->draws=0;
        liveSlots=forest.slots;
    }
    LiveRange *range=&s->ranges[forest.batches];
    range->count=0;
    int fixed=0;
#ifdef TA_FIXED_GPU
    fixed=projective==1 && s_gpu.depth_func==0x206 && fixed_safe();
#endif
    if((!fixed && (projective!=2 || !live_match(&s_gpu.vertex_program))) ||
       forest.paired || forest.horse || forest.overlay || !forest.draw.depth_write ||
       forest.blend==2 || !projective_diffuse_enabled() || s_gpu.sample_mask!=1 ||
       !tex_size_from_format(texture_stage(0)->color)) return 0;
    // One compact native input per guest index. Keep the guest primitive order.
    static unsigned epoch, seen[65536];
    static uint16_t local[65536];
    if(!++epoch) { memset(seen,0,sizeof(seen)); epoch=1; }
    unsigned start=s->used, at=s->indexCount, vertices=0;
#ifdef TA_COMPACT_FIXED
    static unsigned char codes[65536];
    static unsigned draws,empty,direct,crossing,discarded,retained;
    unsigned mixed=0, removed=0;
#endif
    unsigned prefix=fixed?5:192, stride=fixed?3:4;
#ifdef TA_PACK_FIXED
    // Homogeneous positions already include matrix and viewport. Align
    // consecutive fixed inputs to the same three-float4 stride.
    if(fixed) prefix=6;
#ifdef TA_STRIP_WORK
    // fixedVS reads only base+5 and up with TA_REUSE_TRANSFORM.
    // Keep room at the start of the buffer for the first SRV address.
    if(fixed && start>=5) prefix=0;
#endif
#endif
    if(start+prefix+stride*s_gpu.idx_count>524288) return 0;
#ifdef TA_BATCH_LOCAL
    __m128 col[4];
    if(fixed){
        for(unsigned row=0;row<4;row++) col[row]=_mm_loadu_ps(s_gpu.composite+4*row);
        _MM_TRANSPOSE4_PS(col[0],col[1],col[2],col[3]);
    }
#endif
    if(fixed){
#ifndef TA_STRIP_WORK
        memcpy(s->data+start,s_gpu.composite,64);
        memcpy(s->data+start+4,s_gpu.viewport_offset,16);
#endif
    } else memcpy(s->data+start,s_gpu.vertex_program.constants,192*16);
#ifdef TA_STRIP_WORK
    unsigned strip=fixed && s_gpu.prim==NV_PRIM_TRIANGLE_STRIP && s_gpu.idx_count>=3;
    if(fixed){
        static unsigned total,strips,culled;
        ++total;
        if(strip){
            ++strips;
#ifdef TA_PACE_COST
            if(!(strips%32768)){
                const VertexAttr* a=&s_gpu.attr[0], *b=texcoord_attr(), *c=color_attr();
                unsigned seq=1;
                for(unsigned i=1;i<s_gpu.idx_count;i++) seq&=s_gpu.idx[i]==s_gpu.idx[0]+i;
                fprintf(stderr,"[layout] %u %u %u %u %u/%u/%u %u/%u/%u %u/%u/%u\n",forest.flips,
                    s_gpu.idx_count,s_gpu.inline_active,seq,a->type,a->size,a->stride,
                    b->type,b->size,b->stride,c->type,c->size,c->stride);
            }
#endif
#ifdef TA_LINEAR_STRIP
            if(linear_strip(s,start+prefix,col,&at,&mixed)){
                static unsigned linearCount;
                if(++linearCount%1000000==0) fprintf(stderr,"[linear] flip=%u accepted=%u strips=%u\n",forest.flips,linearCount,strips);
                if(at==s->indexCount) return 1;
                vertices=s_gpu.idx_count;
                goto strip_complete;
            }
#endif
            unsigned common=31;
            for(unsigned i=0;i<s_gpu.idx_count;i++){
                unsigned id=s_gpu.idx[i];
                if(seen[id]==epoch) continue;
                seen[id]=epoch;
                local[id]=(uint16_t)vertices;
                float *p=s->data[start+prefix+stride*vertices];
                Nv2aClipVertex h;
                float input[4];
                if(!fetch_attr(&s_gpu.attr[0],id,input) || !packed_clip(&h,col,input)) return 0;
                unsigned mask=strip_planes(h.position);
#ifdef TA_VERIFY_ASYNC
                const float bounds[]={32,608,16,464};
                Nv2aClipVertex ref;
                if(!nv2a_clip_position(&ref,s_gpu.composite,s_gpu.viewport_offset,input) ||
                   memcmp(ref.position,h.position,16)) forest_fail("strip position");
                for(unsigned k=0;k<5;k++)
                    if(((mask>>k)&1)!=(nv2a_clip_distance(&ref,k,bounds)<0)) forest_fail("strip plane");
#endif
                memcpy(p,h.position,16);
                codes[vertices++]=(unsigned char)(mask|128);
                common&=mask;
            }
            if(common){
                ++culled;
                if(culled%1000000==0) fprintf(stderr,"[strip] flip=%u fixed=%u strips=%u culled=%u\n",forest.flips,total,strips,culled);
                return 1;
            }
        }
#ifdef TA_VERIFY_ASYNC
        if(total%500000==0) fprintf(stderr,"[shape] flip=%u fixed=%u strips=%u culled=%u prim=%u idx=%u inline=%u\n",forest.flips,total,strips,culled,s_gpu.prim,s_gpu.idx_count,s_gpu.inline_active);
#endif
    }
#endif
    for(unsigned i=0;;i++) {
        unsigned tri[3];
        if(!nv2a_primitive_triangle(s_gpu.prim,s_gpu.idx_count,i,tri)) break;
        if(at+3>524288) return 0;
#ifdef TA_STRIP_WORK
        if(strip){
            for(unsigned j=0;j<3;j++) s->indices[at++]=local[s_gpu.idx[tri[j]]];
        } else
#endif
        for(unsigned j=0;j<3;j++) {
            unsigned id=s_gpu.idx[tri[j]];
            if(seen[id]!=epoch) {
                seen[id]=epoch;
#ifdef TA_CHECK_VP
                Nv2aVertexOutput raw;
                if(!run_vertex_program(id,&raw)) return 0;
                memcpy(s->rawPosition[start+vertices],raw.reg[0],16);
#endif
                local[id]=(uint16_t)vertices;
                float (*v)[4]=s->data+start+prefix+stride*vertices++;
                if(fixed){
#ifdef TA_REUSE_TRANSFORM
                    if(!fetch_attr(&s_gpu.attr[0],id,v[0])) return 0;
#else
                    if(!fetch_attr(&s_gpu.attr[0],id,v[0]) || !fetch_texcoord_stage(id,0,v[1])) return 0;
                    v[1][2]=v[1][3]=0;
#endif
#ifdef TA_COMPACT_FIXED
                    // Use the same arithmetic and strict outside test as forest_clip.
                    Nv2aClipVertex h;
                    const float bounds[]={32,608,16,464};
#ifdef TA_BATCH_LOCAL
                    if(!packed_clip(&h,col,v[0])) return 0;
#ifdef TA_VERIFY_ASYNC
                    Nv2aClipVertex reference;
                    if(!nv2a_clip_position(&reference,s_gpu.composite,s_gpu.viewport_offset,v[0]) ||
                       memcmp(reference.position,h.position,16)) forest_fail("SIMD position mismatch");
#endif
#else
                    if(!nv2a_clip_position(&h,s_gpu.composite,s_gpu.viewport_offset,v[0])) return 0;
#endif
                    unsigned mask=0;
                    for(unsigned plane=0;plane<5;plane++)
                        if(nv2a_clip_distance(&h,plane,bounds)<0) mask|=1u<<plane;
#ifdef TA_REUSE_TRANSFORM
                    // Reuse the exact homogeneous position used for plane tests.
                    memcpy(v[0],h.position,16);
                    mask|=128; // Attributes pending until a triangle survives.
#endif
                    codes[local[id]]=(unsigned char)mask;
#endif
#ifndef TA_REUSE_TRANSFORM
                    if(!fetch_attr(color_attr(),id,v[2])) nv2a_rc_unpack(0xffffffffu,v[2]);
#endif
                } else
                for(unsigned a=0;a<4;a++){
                    v[a][0]=v[a][1]=v[a][2]=0; v[a][3]=1;
                    if(s_gpu.attr[a].size && !fetch_attr(&s_gpu.attr[a],id,v[a])) return 0;
                }
            }
            s->indices[at++]=local[id];
        }
#ifdef TA_COMPACT_FIXED
        if(fixed){
            unsigned a=s->indices[at-3],b=s->indices[at-2],c=s->indices[at-1];
            // A repeated edge crossing a plane can round differently in each
            // direction. Preserve it unless all three inputs are inside.
            unsigned outside=(codes[a]|codes[b]|codes[c])&31u;
            if((!outside && (a==b || b==c || c==a)) || (codes[a]&codes[b]&codes[c]&31u)){
                at-=3;
                ++removed;
            } else {
                mixed|=outside;
#ifdef TA_REUSE_TRANSFORM
                for(unsigned j=0;j<3;j++){
                    unsigned k=s->indices[at-3+j];
                    if(!(codes[k]&128)) continue;
                    codes[k]&=31;
                    unsigned id=s_gpu.idx[tri[j]];
                    float (*v)[4]=s->data+start+prefix+stride*k;
                    if(!fetch_texcoord_stage(id,0,v[1])) return 0;
                    v[1][2]=v[1][3]=0;
                    if(!fetch_attr(color_attr(),id,v[2])) nv2a_rc_unpack(0xffffffffu,v[2]);
                }
#endif
            }
        }
#endif
    }
#ifdef TA_COMPACT_FIXED
    if(fixed){
#ifdef TA_LINEAR_STRIP
strip_complete:
#endif
        ++draws; discarded+=removed; retained+=(at-s->indexCount)/3;
        if(at==s->indexCount) ++empty;
        else if(mixed) ++crossing;
        else ++direct;
        if(draws%100000==0)
            fprintf(stderr,"[compact] flip=%u draws=%u empty=%u direct=%u crossing=%u removed=%u kept=%u\n",
                forest.flips,draws,empty,direct,crossing,discarded,retained);
        if(at==s->indexCount){
#ifdef TA_COMPARE_FIXED_GPU
            compact_empty=1; return 0;
#else
            return 1; // No placeholder, no slot and no stream allocation.
#endif
        }
        if(!mixed) fixed=2;
    }
#endif
    if(at==s->indexCount) return 0;
    range->base=start;
#ifdef TA_PACK_FIXED
    if(fixed) range->base=start+prefix-5; // fixedVS consumes its first input at base+5.
#endif
    range->first=s->indexCount;
    range->count=at-s->indexCount;
    range->fixed=fixed;
#ifdef TA_FIXED_GPU
    if(fixed){
        static unsigned accepted;
        if(++accepted==1 || accepted%1000000==0)
            fprintf(stderr,"[fixed-indexed] flip=%u accepted=%u\n",forest.flips,accepted);
    }
#endif
    s->used=start+prefix+vertices*stride;
    s->indexCount=at;
    ++s->draws;
    liveFlip=forest.flips;
#if defined(TA_CHECK_VP) || defined(TA_COMPARE_FIXED_GPU)
    return 0; // Retain the original transformed list for the paired draw.
#else
    // Existing collector needs a non-empty entry. The bridge substitutes
    // the indexed draw before rasterization, never renders this sentinel.
    memset(forest.vertices+forest.first,0,3*sizeof(forest.vertices[0]));
    forest.draw.vertex_count+=3;
    return 1;
#endif
}
