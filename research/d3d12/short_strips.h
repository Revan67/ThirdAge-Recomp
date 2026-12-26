// Short, non-inline strips for the fixed-function combat collector.
static int strip_source_span(uint32_t offset, unsigned end, unsigned stride) {
    return offset >= XBOX_CONTIG_BASE &&
        (uint64_t)offset + (uint64_t)end * stride <=
        (uint64_t)XBOX_CONTIG_BASE + xbox_ContiguousAllocatedBytes();
}

// forest_clip stops using original vertices at the first crossing plane.
// A common outside bit on a later plane cannot decide that triangle.
static int strip_reject(unsigned a, unsigned b, unsigned c) {
    unsigned outside = a | b | c;
    unsigned first = outside & (0u - outside);
    return (a & b & c & first) != 0;
}

#if defined(TA_COMBAT_EFFECTS) && defined(TA_BATTLE)
// Only after this draw has emitted through forest_triangle. This proves
// surface setup and the material's filter mode, which are constant within
// the strip. Never skip a second consumer or a possible software fallback.
static int strip_direct_ready(const uint8_t *zeta) {
    return forest.enabled && forest.collecting && !forest.paired && !battle_check &&
        !screen.mode && !fx_mode && !forest_override && zeta == forest.zeta &&
        forest.draw.vertex_count > forest.first &&
        forest.draw.vertex_count <= sizeof(forest.vertices)/sizeof(forest.vertices[0]) - 3;
}

// -1 hands the triangle back to the ordinary rasterizer without writing.
// Snapping can put a point on the clip edge. A nonzero area fully inside
// the closed integer bounds guarantees a nonempty floor/ceil box.
static int strip_emit(PgraphProjectiveVertex *dst, const unsigned order[3],
        const Nv2aClipVertex *vertices, const float xy[][2], const float *depth,
        const float *rw, const float bounds[4]) {
    const float *a = xy[order[0]], *b = xy[order[1]], *c = xy[order[2]];
    float area = (b[0]-a[0])*(c[1]-a[1]) - (b[1]-a[1])*(c[0]-a[0]);
    if (!isfinite(area)) return -1;
    if (area == 0) return 0;
    for (unsigned j = 0; j < 3; ++j) {
        unsigned k = order[j];
        if (!(xy[k][0] >= bounds[0] && xy[k][0] <= bounds[1] &&
              xy[k][1] >= bounds[2] && xy[k][1] <= bounds[3]) ||
            !isfinite(depth[k]) || forest_invalid_z(depth[k]) ||
            !(rw[k] > 0) || !isfinite(rw[k])) return -1;
    }
    for (unsigned j = 0; j < 3; ++j) {
        unsigned k = order[j];
        dst[j].position[0] = xy[k][0];
        dst[j].position[1] = xy[k][1];
        dst[j].position[2] = depth[k];
        dst[j].position[3] = rw[k];
        memcpy(dst[j].uv, vertices[k].uv[0], sizeof(dst[j].uv));
        memcpy(dst[j].diffuse, vertices[k].diffuse, sizeof(dst[j].diffuse));
    }
    return 3;
}
#endif

#ifdef TA_COMBAT_VALIDATE
static unsigned long long checked_strips, checked_strip_tris, checked_strip_rejects;
#endif

// Return the number of original triangles consumed, including rejects.
// A mid-strip flush resumes the ordinary loop at the next triangle.
static unsigned collect_fixed_strip(uint8_t *zeta) {
    unsigned n = s_gpu.idx_count;
    if (!fixed_enabled || !fixed_smooth || !forest.collecting ||
        s_gpu.inline_active || s_gpu.sample_mask != 1 ||
        s_gpu.prim != NV_PRIM_TRIANGLE_STRIP || n < 3 || n > 32)
        return 0;

    const VertexAttr *pos = &s_gpu.attr[0], *uv = texcoord_attr(), *color = color_attr();
    unsigned first = s_gpu.idx[0], end = first + n;
    if (end > 65536 || pos->type != 2 || pos->size != 3 || pos->stride != 20 ||
        uv->type != 2 || uv->size != 2 || uv->stride != 20 ||
        (uint64_t)pos->offset + 12 != uv->offset ||
        color->type != 0 || color->size != 4 || color->stride != 4 ||
        !strip_source_span(pos->offset, end, 20) || !strip_source_span(color->offset, end, 4))
        return 0;
    for (unsigned i = 1; i < n; ++i)
        if (s_gpu.idx[i] != first + i) return 0;

    const uint8_t *mem = (const uint8_t *)xbox_GetMemoryOffset();
    const uint8_t *stream = mem + pos->offset + first * 20;
    const uint8_t *bgra = mem + color->offset + first * 4;
    const float bounds[4] = {(float)s_gpu.clip_x, (float)s_gpu.clip_x + s_gpu.clip_w,
                             (float)s_gpu.clip_y, (float)s_gpu.clip_y + s_gpu.clip_h};
    Nv2aClipVertex vertices[32];
    unsigned plane_masks[32], packed[32], live = 0;
    float xy[32][2], rw[32], depth[32];
    for (unsigned i = 0; i < n; ++i) {
        float in[4];
        memcpy(in, stream + 20*i, 12);
        in[3] = 1;
        if (!nv2a_clip_position(vertices+i, s_gpu.composite, s_gpu.viewport_offset, in))
            return 0;
        unsigned mask = 0;
        for (unsigned p = 0; p < 5; ++p)
            if (nv2a_clip_distance(vertices+i, p, bounds) < 0) mask |= 1u << p;
        plane_masks[i] = mask;
        if (i >= 2 && !strip_reject(plane_masks[i-2], plane_masks[i-1], mask))
            live |= 7u << (i-2);
    }

    // Nothing has been emitted yet. Decode attributes only for vertices
    // needed by surviving triangles, and project fully inside vertices once.
    for (unsigned i = 0; i < n; ++i) {
        if (!(live & (1u << i))) continue;
        Nv2aClipVertex *v = vertices+i;
        const uint8_t *q = bgra + 4*i;
        memcpy(packed+i, q, 4);
        v->diffuse[0] = q[2] / 255.0f;
        v->diffuse[1] = q[1] / 255.0f;
        v->diffuse[2] = q[0] / 255.0f;
        v->diffuse[3] = q[3] / 255.0f;
        float t[4] = {0,0,0,1};
        memcpy(t, stream + 20*i + 12, 8);
        memset(v->uv, 0, sizeof(v->uv));
        texcoord_to_texel(0, t, v->uv[0]);
        if (!isfinite(v->uv[0][0]) || !isfinite(v->uv[0][1])) return 0;
        if (!plane_masks[i]) {
            rw[i] = 1.0f / v->position[3];
            depth[i] = v->position[2] * rw[i];
            for (unsigned k = 0; k < 2; ++k)
                xy[i][k] = truncf(v->position[k] * rw[i] * 16) / 16;
        }
    }

#ifdef TA_COMBAT_VALIDATE
    if (!(++checked_strips % 1000000))
        fprintf(stderr,"[strip-check] strips=%llu triangles=%llu rejected=%llu flip=%u\n",
                checked_strips,checked_strip_tris,checked_strip_rejects,forest.flips);
#endif
    unsigned i;
    for (i = 0; i+2 < n && forest.collecting; ++i) {
        const unsigned a = i + (i & 1), b = i + 1 - (i & 1), c = i + 2;
        const int reject = strip_reject(plane_masks[a], plane_masks[b], plane_masks[c]);
        const unsigned order[3] = {a,b,c};
#ifdef TA_COMBAT_VALIDATE
        uint32_t ids[3];
        Nv2aClipVertex old[3], clipped[NV2A_CLIPPED_TRIANGLE_MAX];
        if (!nv2a_primitive_triangle(s_gpu.prim,n,i,ids)) forest_fail("strip primitive");
        for (unsigned j = 0; j < 3; ++j) {
            unsigned k = order[j];
            if (ids[j] != k || !fixed_vertex(s_gpu.idx[ids[j]], old+j))
                forest_fail("strip index");
            if (reject) continue;
            if (memcmp(old+j, vertices+k, sizeof(*old))) forest_fail("strip attributes");
            if (!plane_masks[k]) {
                float r = 1.0f / old[j].position[3];
                float ref[4] = {truncf(old[j].position[0]*r*16)/16,
                                truncf(old[j].position[1]*r*16)/16, old[j].position[2]*r,r};
                float got[4] = {xy[k][0],xy[k][1],depth[k],rw[k]};
                if (memcmp(got,ref,sizeof(ref))) forest_fail("strip projection");
            }
        }
        if (reject && forest_clip(old,bounds,clipped)) forest_fail("strip rejected visible triangle");
        if (!reject && packed[a] != vertex_color(first+a)) forest_fail("strip color");
        ++checked_strip_tris;
        checked_strip_rejects += reject;
#endif
        if (reject) continue;
        if (plane_masks[a] | plane_masks[b] | plane_masks[c]) {
            Nv2aClipVertex tri[3] = {vertices[a],vertices[b],vertices[c]};
            raster_clipped(tri, packed[a], 1, 1, zeta);
        } else {
#if defined(TA_COMBAT_EFFECTS) && defined(TA_BATTLE)
#ifdef TA_COMBAT_VALIDATE
            PgraphProjectiveVertex predicted[3];
            unsigned before = forest.draw.vertex_count;
            int count = strip_direct_ready(zeta) ?
                strip_emit(predicted,order,vertices,xy,depth,rw,bounds) : -1;
#else
            if (strip_direct_ready(zeta)) {
                int count = strip_emit(forest.vertices + forest.draw.vertex_count,
                                       order,vertices,xy,depth,rw,bounds);
                if (count >= 0) {
                    forest.draw.vertex_count += count;
                    continue;
                }
            }
#endif
#endif
            float w[3] = {rw[a],rw[b],rw[c]};
            float z[3] = {depth[a],depth[b],depth[c]};
            float coords[4][3][2] = {0}, diffuse[3][4];
            for (unsigned j = 0; j < 3; ++j) {
                const Nv2aClipVertex *v = vertices + order[j];
                memcpy(coords[0][j], v->uv[0], sizeof(coords[0][j]));
                memcpy(diffuse[j], v->diffuse, sizeof(diffuse[j]));
            }
            raster_triangle(xy[a],xy[b],xy[c],packed[a],coords,w,z,zeta,diffuse);
#if defined(TA_COMBAT_VALIDATE) && defined(TA_COMBAT_EFFECTS) && defined(TA_BATTLE)
            if (count >= 0) {
                static unsigned long long checks, empty;
                if (!forest.collecting || forest.draw.vertex_count != before + count ||
                    memcmp(forest.vertices + before,predicted,count * sizeof(*predicted)))
                    forest_fail("direct strip vertices");
                empty += count == 0;
                if (!(++checks % 1000000))
                    fprintf(stderr,"[direct-check] triangles=%llu empty=%llu flip=%u\n",
                            checks,empty,forest.flips);
            }
#endif
        }
    }
    return i;
}
