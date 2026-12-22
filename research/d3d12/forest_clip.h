// Before the first crossing plane the original polygon is unchanged.
// Never use an outcode from an original vertex after interpolation.
static inline unsigned forest_clip(const Nv2aClipVertex v[3], const float bounds[4],
                                   Nv2aClipVertex *out) {
    for (unsigned p=0; p<5; ++p) {
        float a=nv2a_clip_distance(v,p,bounds);
        float b=nv2a_clip_distance(v+1,p,bounds);
        float c=nv2a_clip_distance(v+2,p,bounds);
        if (a<0 && b<0 && c<0) return 0;
        if (!(a>=0 && b>=0 && c>=0)) return nv2a_clip_triangle(v,bounds,out);
    }
    memcpy(out,v,3*sizeof(*v));
    return 3;
}
