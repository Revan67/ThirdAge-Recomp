// Scalar coverage and depth stay in the normal rasterizer. Cache decoded
// point BC2 blocks by content, not address: guest textures can be rewritten.
#include <emmintrin.h>
typedef struct {
    uint8_t compressed[16];
    int valid;
    float rgba[16][4];
} ForestBC2Block;

static inline const float *forest_bc2_point(const uint8_t *base, unsigned width,
                                           unsigned u, unsigned v) {
    static _Thread_local ForestBC2Block cache[1024];
    unsigned block=(v>>2)*(width>>2)+(u>>2);
    const uint8_t *src=base+16*block;
    ForestBC2Block *b=&cache[block&1023];
    if(!b->valid || memcmp(b->compressed,src,16)) {
        memcpy(b->compressed,src,16);
        for(unsigned k=0;k<16;k++) {
            uint32_t pixel=0;
            d3d8_dxt_decode_texel(b->compressed,0x0e,k&3,k>>2,4,&pixel);
            nv2a_rc_unpack(pixel,b->rgba[k]);
        }
        b->valid=1;
    }
    return b->rgba[(v&3)*4+(u&3)];
}

static inline uint32_t forest_bc2_color(const float *rgba, const float colors[3][4],
                                        float wa,float wb,float wc,float divisor) {
    // Retain the original multiply/add order and full precision division.
    __m128 a=_mm_mul_ps(_mm_set1_ps(wa),_mm_loadu_ps(colors[0]));
    __m128 b=_mm_mul_ps(_mm_set1_ps(wb),_mm_loadu_ps(colors[1]));
    __m128 c=_mm_mul_ps(_mm_set1_ps(wc),_mm_loadu_ps(colors[2]));
    __m128 d=_mm_div_ps(_mm_add_ps(_mm_add_ps(a,b),c),_mm_set1_ps(divisor));
    __m128 t=_mm_mul_ps(_mm_loadu_ps(rgba),_mm_max_ps(d,_mm_setzero_ps()));
    float color[4];
    _mm_storeu_ps(color,_mm_min_ps(_mm_add_ps(t,t),_mm_set1_ps(1)));
    return nv2a_rc_pack(color);
}
