"""Compare exact fixed-function indexed draws without guest addresses."""
import argparse
import re
from pathlib import Path

# Both paths hash the identical raw dword stream, independent of PAs.
COMMON = br"""
static uint64_t ta_draw_seen[8192];
static unsigned ta_draw_records;
static int ta_draw_capture_ready(void)
{
    static const char *marker;
    static unsigned poll;
    static int initialized, armed;
    if (!initialized) {
        marker = getenv("THIRDAGE_DRAW_ARM_FILE");
        initialized = 1;
    }
    if (!marker || armed) return 1;
    if ((poll++ & 255u) != 0) return 0;
    FILE *file = fopen(marker, "rb");
    if (!file) return 0;
    fclose(file);
    armed = 1;
    fprintf(stderr, "[TA-DRAW-ARMED]\n");
    return 1;
}

static unsigned ta_strip_counts[3];

static unsigned ta_actor_counts[3];
static int ta_actor_slot(unsigned count)
{
    return count == 2838 ? 0 : count == 2052 ? 1 : count == 3444 ? 2 : -1;
}
static unsigned ta_actor_match(unsigned count, uint64_t hash)
{
    static const uint64_t actor_hashes[] = {
        UINT64_C(0x43422a05deb21cc6), UINT64_C(0x765f3886ec618e74), UINT64_C(0x8e819577302fa298)
    };
    int slot = ta_actor_slot(count);
    if (slot < 0 || hash != actor_hashes[slot] || ta_actor_counts[slot] >= 24) return 0;
    return ++ta_actor_counts[slot];
}

static unsigned ta_strip(unsigned prim, unsigned count, uint64_t fingerprint)
{
    if (!getenv("THIRDAGE_DRAW_VERTICES") || prim != 6) return 0;
    unsigned slot;
    if (count == 3794 && fingerprint == UINT64_C(0x28ca55fc39827ecc)) slot = 0;
    else if (count == 2162 && fingerprint == UINT64_C(0xdead6aab87ed9b2b)) slot = 1;
    else if (count == 672 && fingerprint == UINT64_C(0x1c1e53ac1123592c)) slot = 2;
    else return 0;
    if (ta_strip_counts[slot] >= 192) return 0;
    return ++ta_strip_counts[slot];
}
static void ta_words(const char *name, const void *data, unsigned count)
{
    const unsigned char *bytes = data;
    fprintf(stderr, " %s=", name);
    for (unsigned i = 0; i < count; ++i) {
        uint32_t word;
        memcpy(&word, bytes + i * 4, 4);
        fprintf(stderr, "%s%08x", i ? "," : "", word);
    }
}

static uint64_t ta_texture_hash(const uint8_t *data, size_t length)
{
    uint64_t hash = UINT64_C(14695981039346656037);
    for (size_t i = 0; i < length; ++i)
        hash = (hash ^ data[i]) * UINT64_C(1099511628211);
    return hash;
}

static void ta_draw_report(const uint32_t matrix[16], unsigned prim,
                           unsigned count, uint64_t indices)
{
    uint64_t transform = UINT64_C(14695981039346656037);
    for (unsigned i = 0; i < 16; ++i)
        transform = (transform ^ matrix[i]) * UINT64_C(1099511628211);
    uint64_t key = (transform ^ indices) + ((uint64_t)count << 8) + prim;
    unsigned slot = key & 8191;
    for (unsigned n = 0; n < 8192; ++n, slot = (slot + 1) & 8191) {
        if (ta_draw_seen[slot] == key && key != 0) return;
        if (ta_draw_seen[slot] == 0) {
            ta_draw_seen[slot] = key ? key : 1;
            break;
        }
    }
    if (++ta_draw_records > 4096) return;
    fprintf(stderr, "[TA-DRAW] %u %u %016llx %016llx W=%08x,%08x,%08x,%08x\n",
            prim, count, (unsigned long long)indices, (unsigned long long)transform,
            matrix[12], matrix[13], matrix[14], matrix[15]);
}
"""

NATIVE = br"""

    if (getenv("THIRDAGE_DRAW_VERTICES") && programmable_position() &&
        ta_actor_slot(s_gpu.idx_count) >= 0 && ta_draw_capture_ready()) {
        uint64_t hash = UINT64_C(14695981039346656037);
        for (unsigned i = 0; i < s_gpu.idx_count; ++i)
            hash = (hash ^ s_gpu.idx[i]) * UINT64_C(1099511628211);
        unsigned hit = ta_actor_match(s_gpu.idx_count, hash);
        if (hit) {
            const Nv2aVertexProgram *program = &s_gpu.vertex_program;
            fprintf(stderr, "[TA-ACTOR] %u %u %016llx start=%u fmt=%08x\n",
                    s_gpu.idx_count, hit, (unsigned long long)hash, program->start, s_gpu.tex.format_word);
            if (hit == 1) {
                for (unsigned pc = program->start; pc < 136 && program->valid[pc] == 15; ++pc) {
                    fprintf(stderr, "[TA-ACTOR-CODE] %u %u", s_gpu.idx_count, pc - program->start);
                    ta_words("token", program->code[pc], 4);
                    fputc('\n', stderr);
                    if (program->code[pc][3] & 1) break;
                }
            }
            for (unsigned i = 0; i < 8; ++i) {
                unsigned spot = i * (s_gpu.idx_count - 1) / 7;
                unsigned vertex = s_gpu.idx[spot];
                Nv2aVertexOutput out;
                if (!run_vertex_program(vertex, &out)) continue;
                fprintf(stderr, "[TA-ACTOR-VERTEX] %u %u %u %u mask=%x,%x,%x",
                        s_gpu.idx_count, hit, spot, vertex, out.mask[0], out.mask[3], out.mask[9]);
                ta_words("opos", out.reg[0], 4);
                ta_words("od0", out.reg[3], 4);
                ta_words("ot0", out.reg[9], 4);
                fputc('\n', stderr);
            }
        }
    }

    if (s_gpu.transform_mode_known && (s_gpu.transform_mode & 3u) == 0 &&
        s_gpu.skin_mode == 0 && s_gpu.composite_written == 0xffffu &&
        s_gpu.idx_count >= 3 && (ta_draw_records < 4096 ||
        (getenv("THIRDAGE_DRAW_VERTICES") && (s_gpu.idx_count == 3794 ||
         s_gpu.idx_count == 2162 || s_gpu.idx_count == 672))) && ta_draw_capture_ready()) {
        uint32_t bits[16];
        memcpy(bits, s_gpu.composite, sizeof(bits));
        if (((bits[12] | bits[13] | bits[14]) & 0x7fffffff) != 0) {
            uint64_t index_hash = UINT64_C(14695981039346656037);
            for (unsigned j = 0; j < s_gpu.idx_count; ++j)
                index_hash = (index_hash ^ s_gpu.idx[j]) * UINT64_C(1099511628211);

            unsigned occurrence = ta_strip(s_gpu.prim, s_gpu.idx_count, index_hash);
            if (occurrence) {
                fprintf(stderr, "[TA-STRIP] %u %u %016llx clip=%u,%u,%u,%u fixed=%d normalized=%d screen=%d",
                        s_gpu.idx_count, occurrence, (unsigned long long)index_hash,
                        s_gpu.clip_x, s_gpu.clip_y, s_gpu.clip_w, s_gpu.clip_h,
                        fixed_position_ready(), batch_is_normalized_viewport(), batch_is_screen_space());
                ta_words("matrix", bits, 16);
                ta_words("viewport", s_gpu.viewport_offset, 4);
                ta_words("methods", ta_depth_methods, 26);
                ta_words("combiner", &s_gpu.combiner.control, 2);
                ta_words("final", s_gpu.combiner.final, 2);
                for (unsigned stage = 0; stage < 4; ++stage) {
                    const Texture *texture = texture_stage(stage);
                    fprintf(stderr, " tex%u=%u,%u,%u,%u,%u,%u", stage, texture->valid,
                            texture->color, texture->width, texture->height,
                            texture->addr_u, texture->addr_v);
                }
                if (occurrence <= 4) {
                    const Texture *texture = texture_stage(0);
                    if (texture->valid && texture->color == 0x0c &&
                        (texture->width == 128 || texture->width == 256) &&
                        texture->width == texture->height &&
                        texture->offset >= XBOX_CONTIG_BASE) {
                        uint32_t offset = texture->offset - XBOX_CONTIG_BASE;
                        uint32_t length = texture->width * texture->height / 2;
                        if ((uint64_t)offset + length <= xbox_ContiguousAllocatedBytes()) {
                            const uint8_t *memory = (const uint8_t *)xbox_GetMemoryOffset();
                            fprintf(stderr, " base=%u,%016llx", length,
                                    (unsigned long long)ta_texture_hash(memory + texture->offset, length));
                        }
                    }
                }
                fputc('\n', stderr);
                for (unsigned k = 0; k < 8; ++k) {
                    unsigned spot = k * (s_gpu.idx_count - 1) / 7;
                    unsigned vertex = s_gpu.idx[spot];
                    float xyzw[4];
                    fprintf(stderr, "[TA-POS] %u %u %u %u", s_gpu.idx_count, occurrence, spot, vertex);
                    if (fetch_attr(&s_gpu.attr[0], vertex, xyzw)) ta_words("pos", xyzw, 4);
                    for (unsigned stage = 0; stage < 4; ++stage) {
                        char name[8];
                        snprintf(name, sizeof(name), "uv%u", stage);
                        if (stage == 0 && fetch_attr(color_attr(), vertex, xyzw)) ta_words("diffuse", xyzw, 4);
                        if (fetch_attr(stage ? &s_gpu.attr[9 + stage] : texcoord_attr(), vertex, xyzw))
                            ta_words(name, xyzw, 4);
                    }
                    fputc('\n', stderr);
                }
            }
            ta_draw_report(bits, s_gpu.prim, s_gpu.idx_count, index_hash);
        }
    }
"""

XEMU = br"""

        if (getenv("THIRDAGE_DRAW_VERTICES") && ta_actor_slot(pg->inline_elements_length) >= 0 &&
            GET_MASK(pgraph_reg_r(pg, NV_PGRAPH_CSV0_D), NV_PGRAPH_CSV0_D_MODE) == 2) {
            uint64_t hash = UINT64_C(14695981039346656037);
            for (unsigned i = 0; i < pg->inline_elements_length; ++i)
                hash = (hash ^ pg->inline_elements[i]) * UINT64_C(1099511628211);
            unsigned hit = ta_actor_match(pg->inline_elements_length, hash);
            if (hit) {
                unsigned start = GET_MASK(pgraph_reg_r(pg, NV_PGRAPH_CSV0_C),
                                          NV_PGRAPH_CSV0_C_CHEOPS_PROGRAM_START);
                fprintf(stderr, "[TA-ACTOR] %u %u %016llx start=%u fmt=%08x\n",
                        pg->inline_elements_length, hit, (unsigned long long)hash,
                        start, pgraph_reg_r(pg, NV_PGRAPH_TEXFMT0));
                if (hit == 1) {
                    for (unsigned pc = start; pc < NV2A_MAX_TRANSFORM_PROGRAM_LENGTH; ++pc) {
                        fprintf(stderr, "[TA-ACTOR-CODE] %u %u", pg->inline_elements_length, pc - start);
                        ta_words("token", pg->program_data[pc], 4);
                        fputc('\n', stderr);
                        if (pg->program_data[pc][3] & 1) break;
                    }
                }
            }
        }

        if (getenv("XEMU_THIRDAGE_DRAW_TRACE") &&
            (ta_draw_records < 4096 || (getenv("THIRDAGE_DRAW_VERTICES") &&
             (pg->inline_elements_length == 3794 || pg->inline_elements_length == 2162 ||
              pg->inline_elements_length == 672))) &&
            ta_draw_capture_ready()) {
            uint32_t bits[16];
            memcpy(bits, pg->vsh_constants[NV_IGRAPH_XF_XFCTX_CMAT0], sizeof(bits));
            if (((bits[12] | bits[13] | bits[14]) & 0x7fffffff) != 0) {
                uint64_t index_hash = UINT64_C(14695981039346656037);
                for (unsigned j = 0; j < pg->inline_elements_length; ++j)
                    index_hash = (index_hash ^ pg->inline_elements[j]) * UINT64_C(1099511628211);

                unsigned occurrence = ta_strip(pg->primitive_mode, pg->inline_elements_length, index_hash);
                if (occurrence) {
                    const VertexAttribute *attr = &pg->vertex_attributes[0];
                    fprintf(stderr, "[TA-STRIP] %u %u %016llx clip=%u,%u,%u,%u mode=%u ctl=%08x min=%08x max=%08x clamp=%08x format=%u components=%u",
                            pg->inline_elements_length, occurrence, (unsigned long long)index_hash,
                            pg->surface_shape.clip_x, pg->surface_shape.clip_y,
                            pg->surface_shape.clip_width, pg->surface_shape.clip_height,
                            GET_MASK(pgraph_reg_r(pg, NV_PGRAPH_CSV0_D), NV_PGRAPH_CSV0_D_MODE),
                            pgraph_reg_r(pg, NV_PGRAPH_CONTROL_0), pgraph_reg_r(pg, NV_PGRAPH_ZCLIPMIN),
                            pgraph_reg_r(pg, NV_PGRAPH_ZCLIPMAX), pgraph_reg_r(pg, NV_PGRAPH_ZCOMPRESSOCCLUDE),
                            attr->format, attr->count);
                    ta_words("matrix", bits, 16);
                    ta_words("viewport", pg->vsh_constants[NV_IGRAPH_XF_XFCTX_VPOFF], 4);
                    ta_words("scale", pg->vsh_constants[NV_IGRAPH_XF_XFCTX_VPSCL], 4);
                    fprintf(stderr, " blend=%08x combiner=%08x,%08x final=%08x,%08x",
                            pgraph_reg_r(pg, NV_PGRAPH_BLEND), pgraph_reg_r(pg, NV_PGRAPH_COMBINECTL),
                            pgraph_reg_r(pg, NV_PGRAPH_SHADERPROG), pgraph_reg_r(pg, NV_PGRAPH_COMBINESPECFOG0),
                            pgraph_reg_r(pg, NV_PGRAPH_COMBINESPECFOG1));
                    for (unsigned stage = 0; stage < 4; ++stage) {
                        uint32_t address = pgraph_reg_r(pg, NV_PGRAPH_TEXADDRESS0 + stage * 4);
                        fprintf(stderr, " tex%u=%08x,%08x,%08x,%u", stage, address,
                                pgraph_reg_r(pg, NV_PGRAPH_TEXFMT0 + stage * 4),
                                pgraph_reg_r(pg, NV_PGRAPH_TEXCTL0_0 + stage * 4),
                                (unsigned)pg->texture_matrix_enable[stage]);
                    }
                    fprintf(stderr, " filter=%08x setup=%08x fog=%08x lighting=%u",
                            pgraph_reg_r(pg, NV_PGRAPH_TEXFILTER0),
                            pgraph_reg_r(pg, NV_PGRAPH_SETUPRASTER),
                            pgraph_reg_r(pg, NV_PGRAPH_CONTROL_3),
                            !!(pgraph_reg_r(pg, NV_PGRAPH_CSV0_C) & NV_PGRAPH_CSV0_C_LIGHTING));
                    if (occurrence <= 4) {
                        uint32_t format = pgraph_reg_r(pg, NV_PGRAPH_TEXFMT0);
                        unsigned u = GET_MASK(format, NV_PGRAPH_TEXFMT0_BASE_SIZE_U);
                        unsigned v = GET_MASK(format, NV_PGRAPH_TEXFMT0_BASE_SIZE_V);
                        if (GET_MASK(format, NV_PGRAPH_TEXFMT0_COLOR) == 0x0c &&
                            (u == 7 || u == 8) && u == v) {
                            hwaddr offset = pgraph_get_texture_phys_addr(pg, 0);
                            unsigned length = 1u << (u + v - 1);
                            if (offset + length <= memory_region_size(d->vram))
                                fprintf(stderr, " base=%u,%016llx", length,
                                    (unsigned long long)ta_texture_hash(d->vram_ptr + offset, length));
                        }
                    }
                    fputc('\n', stderr);
                    hwaddr length = 0;
                    const uint8_t *data = NULL;
                    if (attr->format == NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F &&
                        attr->count >= 1 && attr->count <= 4 && attr->size == 4)
                        data = nv_dma_map(d, attr->dma_select ? pg->dma_vertex_b : pg->dma_vertex_a, &length);
                    for (unsigned k = 0; k < 8; ++k) {
                        unsigned spot = k * (pg->inline_elements_length - 1) / 7;
                        unsigned vertex = pg->inline_elements[spot];
                        uint64_t offset = (uint64_t)attr->offset + (uint64_t)vertex * attr->stride;
                        fprintf(stderr, "[TA-POS] %u %u %u %u", pg->inline_elements_length, occurrence, spot, vertex);
                        if (data && offset <= length && attr->count * 4 <= length - offset) {
                            uint32_t words[4] = {0, 0, 0, 0x3f800000};
                            memcpy(words, data + offset, attr->count * 4);
                            ta_words("pos", words, 4);
                        }
                        const VertexAttribute *diffuse = &pg->vertex_attributes[3];
                        if (diffuse->format == NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_UB_D3D &&
                            diffuse->count == 4 && diffuse->size == 1) {
                            hwaddr color_length;
                            const uint8_t *color_data = nv_dma_map(d, diffuse->dma_select ?
                                pg->dma_vertex_b : pg->dma_vertex_a, &color_length);
                            uint64_t color_offset = (uint64_t)diffuse->offset + (uint64_t)vertex * diffuse->stride;
                            if (color_offset <= color_length && 4 <= color_length - color_offset)
                                ta_words("diffuse_packed", color_data + color_offset, 1);
                        }
                        for (unsigned stage = 0; stage < 4; ++stage) {
                            const VertexAttribute *uv = &pg->vertex_attributes[9 + stage];
                            if (uv->format != NV097_SET_VERTEX_DATA_ARRAY_FORMAT_TYPE_F ||
                                uv->count < 1 || uv->count > 4 || uv->size != 4) continue;
                            hwaddr uv_length;
                            const uint8_t *uv_data = nv_dma_map(d, uv->dma_select ?
                                pg->dma_vertex_b : pg->dma_vertex_a, &uv_length);
                            uint64_t uv_offset = (uint64_t)uv->offset + (uint64_t)vertex * uv->stride;
                            if (uv_offset > uv_length || uv->count * 4 > uv_length - uv_offset) continue;
                            uint32_t words[4] = {0, 0, 0, 0x3f800000};
                            char name[8];
                            memcpy(words, uv_data + uv_offset, uv->count * 4);
                            snprintf(name, sizeof(name), "uv%u", stage);
                            ta_words(name, words, 4);
                        }
                        fputc('\n', stderr);
                    }
                }
                ta_draw_report(bits, pg->primitive_mode, pg->inline_elements_length, index_hash);
            }
        }
"""


def xemu_overlay(raw):
    anchor = b"    } else if (pg->inline_elements_length) {"
    function = b"        glDrawElements(r->shader_binding->gl_primitive_mode,"
    include = b'#include "renderer.h"'
    for marker in (anchor, function, include):
        if raw.count(marker) != 1:
            raise ValueError(f"unexpected xemu draw source: {marker!r}")
    # The helper needs only types and stdio provided by osdep.h.
    return raw.replace(include, include + b"\n" + COMMON).replace(function, XEMU + function)


def draw_keys(path):
    expression = re.compile(r"^\[TA-DRAW\] (\d+ \d+ [0-9a-f]{16} [0-9a-f]{16} W=[0-9a-f,]+)$")
    keys = set()
    for line in path.read_text(errors="replace").splitlines():
        match = expression.fullmatch(line)
        if match:
            keys.add(match[1])
    return keys


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("mode", choices=("overlay", "compare"))
    parser.add_argument("first", type=Path)
    parser.add_argument("second", type=Path)
    args = parser.parse_args()
    if args.mode == "overlay":
        overlay = xemu_overlay(args.first.read_bytes())
        with args.second.open("xb") as output:
            output.write(overlay)
        return
    reference, native = draw_keys(args.first), draw_keys(args.second)
    shared = sorted(reference & native)
    print(f"xemu={len(reference)} native={len(native)} exact(draw-state)={len(shared)}")
    for item in shared[:12]:
        print(item)
    if not shared:
        raise SystemExit(1)


if __name__ == "__main__":
    main()
