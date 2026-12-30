/* Portable title font. Reads simple outlines in this disc's PFR2 face.
 * One presenter owns the cache. Never retain a pointer into guest memory.
 * Fail back to the guest draw for unsupported records, including transformed components. */
#ifndef TA_PFR_H
#define TA_PFR_H
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

typedef struct { int offset, size, advance; } TaPfrGlyph;
static struct {
    int ready;
    TaPfrGlyph glyph[127];
    unsigned char bytes[26047];
} ta_pfr_face;

static int ta_pfr_init(const unsigned char *bytes, size_t size)
{
    ta_pfr_face.ready = 0;
    /* The resource is identified by the title data version, physical face
     * name, units and character table size. Only read the ASCII prefix. */
    if (!bytes || size != sizeof ta_pfr_face.bytes ||
        memcmp(bytes, "PFR2", 4) ||
        memcmp(bytes + 0x66, "Neue Hammer Unziale LT Std", 26) ||
        memcmp(bytes + 0x56, "\0\x28\x03\xe8", 4) ||
        memcmp(bytes + 0x858, "\x01\xd7", 2)) return 0;
    const unsigned char *p = bytes + 0x85a;
    int code = -1, width = 0, pos = 0xf65;
    for (int i = 0; i < 96; ++i) {
        /* This prefix has short lengths and single-byte forward skips. */
        unsigned flags = *p++;
        if (flags & 0xb2) return 0;
        code += 1 + ((flags & 1) ? *p++ : 0);
        if (code != (i ? i + 31 : 0)) return 0;
        switch ((flags >> 2) & 3) {
            case 1: width += *p++; break;
            case 2: width -= *p++; break;
            case 3: width = p[0] * 256 + p[1]; p += 2; break;
        }
        int len = *p++;
        if (flags & 0x40) pos += *p++;
        if (width < 0 || width > 4096 || pos + len > (int)size) return 0;
        ta_pfr_face.glyph[code] = (TaPfrGlyph){pos, len, width};
        pos += len;
    }
    memcpy(ta_pfr_face.bytes, bytes, size);
    ta_pfr_face.ready = 1;
    return 1;
}

typedef struct {
    const unsigned char *bytes;
    int nibble, end, invalid;
    int count[2], grid[2][16], prev[2], cur[2];
} TaPfrReader;

static int ta_pfr_read(TaPfrReader *r, int n)
{
    if (r->nibble + n > r->end) { r->invalid = 1; return 0; }
    int value = 0;
    while (n-- > 0) {
        int i = r->nibble++;
        value = value * 16 + ((r->bytes[i / 2] >> ((i & 1) ? 0 : 4)) & 15);
    }
    return value;
}

static int ta_pfr_signed(TaPfrReader *r, int n)
{
    int sign = 1 << (4 * n - 1);
    return (ta_pfr_read(r, n) ^ sign) - sign;
}

static int ta_pfr_delta(TaPfrReader *r)
{
    int v = ta_pfr_signed(r, 3);
    return (v >= -128 && v < 128) ? v * 256 + ta_pfr_signed(r, 2) : v;
}

/* A grid reference counts strictly beyond the current coordinate. When
 * omitted on a tangent, continue in the direction of the previous point. */
static int ta_pfr_grid(const TaPfrReader *r, int axis, int step)
{
    int v = r->cur[axis], count = r->count[axis];
    const int *grid = r->grid[axis];
    if (!step) step = (v > r->prev[axis]) - (v < r->prev[axis]);
    if (step > 0) {
        int i = 0;
        while (i < count && grid[i] <= v) ++i;
        if (i < count) return grid[i + step <= count ? i + step - 1 : count - 1];
    } else if (step < 0) {
        int i = count - 1;
        while (i >= 0 && grid[i] >= v) --i;
        if (i >= 0) return grid[i + step >= -1 ? i + step + 1 : 0];
    }
    return v;
}

typedef struct { float x, y; } TaPfrPoint;
static TaPfrPoint ta_pfr_point(TaPfrReader *r, int mode, int implied)
{
    for (int axis = 0; axis < 2; ++axis, mode >>= 2) {
        int v = r->cur[axis];
        switch (mode & 3) {
            case 0:
                if (implied == 2) v += v - r->prev[axis];
                if (implied == axis) v = ta_pfr_grid(r, axis, 0);
                break;
            case 1: v += ta_pfr_read(r, 1) - 8; break;
            case 2: {
                int d = ta_pfr_signed(r, 2);
                if (d >= -8 && d < 8) v = ta_pfr_grid(r, axis, d < 0 ? d : d + 1);
                else v += d;
                break;
            }
            case 3: v += ta_pfr_delta(r); break;
        }
        r->prev[axis] = r->cur[axis];
        if (v < -100 || v > 100) { r->invalid = 1; v = 0; }
        r->cur[axis] = v;
    }
    return (TaPfrPoint){(float)r->cur[0], (float)r->cur[1]};
}

/* Expand packed cubic control formats into three (X,Y) mode pairs. */
static int ta_pfr_curve(TaPfrReader *r, int op)
{
    if (op <= 10) {
        int d = op < 9 ? 15 : ta_pfr_read(r, 1);
        int fmt = 0x50 + ((d & 2) << 3) + ((d & 4) << 4);
        if (op & 1) return fmt | (1 + (d & 1)) | ((1 + (d >> 3)) << 10);
        return fmt | ((1 + (d & 1)) << 2) | ((1 + (d >> 3)) << 8);
    }
    if (op == 11) {
        int d = ta_pfr_read(r, 2);
        return (d & 3) | ((d & 60) << 2) | ((d & 192) << 4);
    }
    if (op == 12) return ta_pfr_read(r, 2) << 2;
    if (op == 13) {
        static const int formats[16] = {
            0xfff, 0x3aa, 0xcaa, 0xaa3, 0xaac, 0xaaa, 0x2aa, 0x8aa,
            0xaa2, 0xaa8, 0x0aa, 0x555, 0x155, 0x455, 0x551, 0x554
        };
        return formats[ta_pfr_read(r, 1)];
    }
    if (op == 14) {
        int d = ta_pfr_read(r, 2);
        int first = (d & 7) + 1, third = (d >> 5) + 1;
        first += (first > 2) + (first > 5);
        third += (third > 2) + (third > 5);
        return first | ((5 + ((d >> 3) & 1) + ((d >> 2) & 4)) << 4) | (third << 8);
    }
    return ta_pfr_read(r, 3);
}

enum { TA_PFR_EDGES = 3072 };
typedef struct { TaPfrPoint a, b; } TaPfrEdge;
typedef struct { int n; TaPfrEdge e[TA_PFR_EDGES]; } TaPfrPath;

static void ta_pfr_line(TaPfrPath *path, TaPfrPoint a, TaPfrPoint b)
{
    if (path->n < TA_PFR_EDGES && (a.x != b.x || a.y != b.y))
        path->e[path->n++] = (TaPfrEdge){a, b};
}

static int ta_pfr_component(TaPfrPath *path, TaPfrGlyph g)
{
    TaPfrReader r = {0};
    r.bytes = ta_pfr_face.bytes + g.offset;
    r.end = g.size * 2;
    int flags = ta_pfr_read(&r, 2);
    /* Short positive grid deltas with optional signed starting points. */
    if (flags & 0xc2) return 0;
    int counts = (flags & 1) ? ta_pfr_read(&r, 2) : 0;
    for (int axis = 0; axis < 2; ++axis) {
        int n = (counts >> (axis * 4)) & 15, v = 0;
        for (int i = 0; i < n; ++i) {
            v += (!i && (flags & (16 << axis))) ? ta_pfr_signed(&r, 3) : ta_pfr_read(&r, 2);
            r.grid[axis][i] = v;
        }
        r.count[axis] = n;
    }
    r.nibble += r.nibble & 1;
    if (flags & 8) {
        int extra = ta_pfr_read(&r, 2);
        for (int i = 0; i < extra; ++i) {
            int size = ta_pfr_read(&r, 2);
            r.nibble += (size + 1) * 2;
            if (r.nibble > r.end) return 0;
        }
    }
    TaPfrPoint current = {0}, start = {0};
    int first = 1;
    while (!r.invalid && r.nibble + 1 < r.end) {
        int op = first ? 6 : ta_pfr_read(&r, 1);
        if (op == 6) {
            if (!first) ta_pfr_line(path, current, start);
            int mode = ta_pfr_read(&r, 1);
            current = start = ta_pfr_point(&r, mode, -1);
            first = 0;
        } else if (op < 6) {
            TaPfrPoint next;
            if (op == 5) {
                int mode = ta_pfr_read(&r, 1);
                next = ta_pfr_point(&r, mode, -1);
            } else {
                int axis, value;
                if (!op) {
                    int d = ta_pfr_read(&r, 1);
                    axis = d >> 3;
                    d &= 7;
                    value = ta_pfr_grid(&r, axis, d < 4 ? d + 1 : d - 8);
                } else {
                    axis = (op - 1) & 1;
                    value = r.cur[axis] + (op <= 2 ? ta_pfr_signed(&r, 2) : ta_pfr_delta(&r));
                }
                if (value < -100 || value > 100) return 0;
                r.prev[0] = r.cur[0];
                r.prev[1] = r.cur[1];
                r.cur[axis] = value;
                next = (TaPfrPoint){(float)r.cur[0], (float)r.cur[1]};
            }
            ta_pfr_line(path, current, next);
            current = next;
        } else {
            int fmt = ta_pfr_curve(&r, op);
            int axis = (op & 1) ? 0 : 1;
            TaPfrPoint a = current;
            TaPfrPoint b = ta_pfr_point(&r, fmt, op >= 13 ? 2 : -1);
            TaPfrPoint c = ta_pfr_point(&r, fmt >> 4, op >= 13 ? -1 : axis);
            TaPfrPoint d = ta_pfr_point(&r, fmt >> 8, op >= 13 ? -1 : 1 - axis);
            for (int i = 1; i <= 12; ++i) {
                float t = i / 12.f, u = 1.f - t;
                float w = u*u*u, x = 3*u*u*t, y = 3*u*t*t, z = t*t*t;
                TaPfrPoint next = { w*a.x + x*b.x + y*c.x + z*d.x,
                                    w*a.y + x*b.y + y*c.y + z*d.y };
                ta_pfr_line(path, current, next);
                current = next;
            }
        }
    }
    ta_pfr_line(path, current, start);
    return !r.invalid && path->n && path->n < TA_PFR_EDGES;
}

/* An untransformed multipart glyph (for example, the dot and stem of
 * a lowercase i) references adjacent programs immediately before it. */
static int ta_pfr_outline(TaPfrPath *path, int code)
{
    TaPfrGlyph g = ta_pfr_face.glyph[code];
    if (g.size <= 0) return 0;
    path->n = 0;
    const unsigned char *record = ta_pfr_face.bytes + g.offset;
    if (!(record[0] & 128)) return ta_pfr_component(path, g);
    int parts = record[0] & 127;
    if (!parts || g.size != 1 + 2 * parts) return 0;
    for (int i = 0; i < parts; ++i) {
        if (record[2*i+1]) return 0;
        g.size = record[2*i+2];
        g.offset -= g.size;
        if (g.size <= 0 || g.offset < 0xf65 || !ta_pfr_component(path, g)) return 0;
    }
    return 1;
}

/* Work in 40 outline units per em. Advances are stored in 1000 metric units. */
static int ta_pfr_measure(const char *ascii, float tracking, float bounds[4])
{
    if (!ta_pfr_face.ready || !ascii || !bounds || !isfinite(tracking) || fabsf(tracking) > 100.f) return 0;
    TaPfrPath path;
    float pen = 0;
    bounds[0] = bounds[1] = 1e6f;
    bounds[2] = bounds[3] = -1e6f;
    for (int i = 0; ascii[i]; ++i) {
        unsigned char code = (unsigned char)ascii[i];
        if (i >= 128 || code < 32 || code > 126) return 0;
        if (code != ' ') {
            if (!ta_pfr_outline(&path, code)) return 0;
            for (int j = 0; j < path.n; ++j) {
                float x = pen + path.e[j].a.x, y = path.e[j].a.y;
                if (x < bounds[0]) bounds[0] = x;
                if (y < bounds[1]) bounds[1] = y;
                if (x > bounds[2]) bounds[2] = x;
                if (y > bounds[3]) bounds[3] = y;
            }
        }
        pen += ta_pfr_face.glyph[code].advance * 0.04f + tracking;
    }
    return bounds[2] > bounds[0] && bounds[3] > bounds[1];
}

typedef struct { float x; int delta; } TaPfrCross;

static int ta_pfr_render_spaced(const char *ascii, unsigned char *dst, int width,
                                int height, int stride, float tracking)
{
    enum { SAMPLES = 8 };
    float bounds[4];
    if (!dst || width < 1 || width > 4096 || height < 1 || height > 512 ||
        stride < width || !ta_pfr_measure(ascii, tracking, bounds)) return 0;
    float sx = width / (bounds[2] - bounds[0]);
    float sy = height / (bounds[3] - bounds[1]);
    float pen = -bounds[0];
    TaPfrPath path;
    TaPfrCross hits[TA_PFR_EDGES];
    float coverage[4096];
    for (int j = 0; j < height; ++j) memset(dst + (size_t)j * stride, 0, width);
    for (int i = 0; ascii[i]; ++i) {
        int code = ascii[i];
        float offset = pen;
        pen += ta_pfr_face.glyph[code].advance * 0.04f + tracking;
        if (code == ' ') continue;
        if (!ta_pfr_outline(&path, code)) return 0;
        for (int row = 0; row < height; ++row) {
            memset(coverage, 0, (size_t)width * sizeof(float));
            for (int s = 0; s < SAMPLES; ++s) {
                float y = bounds[3] - (row + (s + .5f) / SAMPLES) / sy;
                int n = 0;
                /* Half-open crossings avoid double hits at contour vertices. */
                for (int k = 0; k < path.n; ++k) {
                    TaPfrPoint a = path.e[k].a, b = path.e[k].b;
                    if ((a.y > y) == (b.y > y)) continue;
                    float x = (offset + a.x + (b.x-a.x)*((y-a.y)/(b.y-a.y))) * sx;
                    if (x < 0) x = 0;
                    if (x > width) x = (float)width;
                    int j = n++;
                    while (j > 0 && hits[j-1].x > x) { hits[j] = hits[j-1]; --j; }
                    hits[j] = (TaPfrCross){x, b.y > a.y ? 1 : -1};
                }
                int winding = 0;
                for (int k = 0; k + 1 < n; ++k) {
                    winding += hits[k].delta;
                    if (winding == 0) continue;
                    float a = hits[k].x, b = hits[k+1].x;
                    for (int x = (int)a; x < b; ++x)
                        coverage[x] += (x+1 < b ? x+1 : b) - (x > a ? x : a);
                }
            }
            unsigned char *line = dst + (size_t)row * stride;
            for (int x = 0; x < width; ++x) {
                int alpha = (int)(coverage[x] * (255.f / SAMPLES) + .5f);
                if (alpha > line[x]) line[x] = (unsigned char)(alpha > 255 ? 255 : alpha);
            }
        }
    }
    return 1;
}

static int ta_pfr_render(const char *ascii, unsigned char *dst,
                         int width, int height, int stride)
{
    return ta_pfr_render_spaced(ascii, dst, width, height, stride, 0);
}
#endif
