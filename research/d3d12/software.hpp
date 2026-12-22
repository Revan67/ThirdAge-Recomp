// Restricted replay of raster_triangle's smooth, point-sampled double-modulate path.
// Verify against the original software-vs-D3D11 capture before using as a reference.
#include "../kernel/nv2a_combiner.h"
#include "../kernel/nv2a_projective_clip.h"
#include "../kernel/nv2a_texture_address.h"
#include "../d3d/d3d8_swizzle.h"

static float edge(const float* a, const float* b, float x, float y) {
    return (b[0]-a[0])*(y-a[1]) - (b[1]-a[1])*(x-a[0]);
}

void software(const PgraphProjectiveDraw& d, const PgraphProjectiveVertex* vertices,
              const BYTE* texture, UINT* color, UINT* depth) {
    for (UINT first=0; first<d.vertex_count; first+=3) {
        auto v = vertices + first;
        auto a = v[0].position;
        auto b = v[1].position;
        auto c = v[2].position;
        float area = edge(a,b,c[0],c[1]);
        if (!area) continue;
        float diffuse[3][4];
        for (int i=0; i<3; ++i) memcpy(diffuse[i],v[i].diffuse,sizeof(diffuse[i]));
        int left = int(fmaxf(float(d.left),floorf(fminf(a[0],fminf(b[0],c[0])))));
        int right = int(fminf(float(d.right),ceilf(fmaxf(a[0],fmaxf(b[0],c[0])))));
        int top = int(fmaxf(float(d.top),floorf(fminf(a[1],fminf(b[1],c[1])))));
        int bottom = int(fminf(float(d.bottom),ceilf(fmaxf(a[1],fmaxf(b[1],c[1])))));
        for (int y=top; y<bottom; ++y) for (int x=left; x<right; ++x) {
            float u = edge(b,c,x+.5f,y+.5f);
            float t = edge(c,a,x+.5f,y+.5f);
            float w = edge(a,b,x+.5f,y+.5f);
            if (!((u>=0 && t>=0 && w>=0) || (u<=0 && t<=0 && w<=0))) continue;
            float z = (u*a[2]+t*b[2]+w*c[2])/area;
            if (!(z>=0 && z<=16777215)) continue;
            UINT index = y*d.width+x;
            UINT value = UINT(floor(double(z)+0.5));
            if (value < (depth[index]>>8)) continue;
            float weights[] = {u*a[3], t*b[3], w*c[3]};
            float divisor = weights[0]+weights[1]+weights[2];
            if (!divisor) continue;
            auto coord = [&](int k) {
                return (weights[0]*v[0].uv[k]+weights[1]*v[1].uv[k]+weights[2]*v[2].uv[k])/divisor;
            };
            UINT texel;
            d3d8_dxt_decode_texel(texture,0x0c,nv2a_address_texel(coord(0),d.texture_width,d.address_u),
                                 nv2a_address_texel(coord(1),d.texture_height,d.address_v),d.texture_width,&texel);
            float lighting[4], sample[4], result[4];
            nv2a_projective_diffuse(diffuse,weights,divisor,lighting);
            nv2a_rc_unpack(texel,sample);
            nv2a_rc_double_modulate(sample,lighting,result);
            UINT packed = nv2a_rc_pack(result);
            if ((packed>>24)<=d.alpha_ref) continue;
            color[index] = packed;
            depth[index] = (value<<8) | (depth[index]&255);
        }
    }
}
