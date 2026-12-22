"""Sample synchronous NV2A CPU path timings without changing draw decisions."""

STATE = br"""
typedef struct TaGpuTime {
    uint64_t calls, samples, ticks;
} TaGpuTime;
enum { TA_RENDER_TIMERS = 8 };
static TaGpuTime ta_gpu_time[TA_RENDER_TIMERS];
static uint32_t ta_sample_state[2] = {0xD532267Bu, 0x322774FDu};

static uint64_t ta_gpu_ticks(void)
{
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return (uint64_t)value.QuadPart;
}

static void ta_gpu_report(void)
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    fprintf(stderr, "[RENDER-TIME] hz=%llu", (unsigned long long)frequency.QuadPart);
    for (unsigned i = 0; i < TA_RENDER_TIMERS; ++i) {
        const TaGpuTime *time = &ta_gpu_time[i];
        fprintf(stderr, " %llu/%llu/%llu", (unsigned long long)time->calls,
                (unsigned long long)time->samples, (unsigned long long)time->ticks);
    }
    fputc('\n', stderr);
}

static uint64_t ta_gpu_time_begin(unsigned kind, unsigned mask)
{
    TaGpuTime *time = &ta_gpu_time[kind];
    if ((time->calls++ & mask) != 0) return 0;
    ++time->samples;
    return ta_gpu_ticks();
}

/* Randomize the sample phase to avoid repeatedly choosing the same material
 * or fragment position from periodic draw sequences. */
static uint64_t ta_fragment_time_begin(unsigned kind)
{
    uint32_t *state = &ta_sample_state[kind - 6];
    TaGpuTime *time = &ta_gpu_time[kind];
    ++time->calls;
    *state = *state * 1664525u + 1013904223u;
    if (*state >> 20) return 0;
    ++time->samples;
    return ta_gpu_ticks();
}

static void ta_gpu_time_end(unsigned kind, uint64_t start)
{
    if (start) ta_gpu_time[kind].ticks += ta_gpu_ticks() - start;
}
"""


COMBINER_PROFILE = br"""
enum { TA_COMBINER_PROGRAMS = 128, TA_COMBINER_TOP = 6 };
typedef struct TaCombinerProgram {
    uint32_t control, shader, final[2], stage[8][4];
    uint64_t samples;
} TaCombinerProgram;
static TaCombinerProgram ta_combiner_programs[TA_COMBINER_PROGRAMS];
static uint64_t ta_combiner_dropped;

static void ta_combiner_sample(const Nv2aCombiner *combiner)
{
    TaCombinerProgram key = {0};
    key.control = combiner->control;
    key.shader = combiner->shader;
    memcpy(key.final, combiner->final, sizeof(key.final));
    for (unsigned i = 0; i < (key.control & 255u) && i < 8; ++i) {
        key.stage[i][0] = combiner->rgb_in[i];
        key.stage[i][1] = combiner->rgb_out[i];
        key.stage[i][2] = combiner->alpha_in[i];
        key.stage[i][3] = combiner->alpha_out[i];
    }
    for (unsigned i = 0; i < TA_COMBINER_PROGRAMS; ++i) {
        TaCombinerProgram *entry = &ta_combiner_programs[i];
        if (!entry->samples) {
            *entry = key;
        } else if (memcmp(&key, entry, offsetof(TaCombinerProgram, samples))) {
            continue;
        }
        ++entry->samples;
        return;
    }
    ++ta_combiner_dropped;
}

static void ta_combiner_report(void)
{
    uint64_t total = ta_combiner_dropped;
    for (unsigned i = 0; i < TA_COMBINER_PROGRAMS; ++i)
        total += ta_combiner_programs[i].samples;
    fprintf(stderr, "[COMBINER-PROFILE] samples=%llu dropped=%llu\n",
            (unsigned long long)total, (unsigned long long)ta_combiner_dropped);
    for (unsigned rank = 0; rank < TA_COMBINER_TOP; ++rank) {
        TaCombinerProgram *top = &ta_combiner_programs[0];
        for (unsigned i = 1; i < TA_COMBINER_PROGRAMS; ++i)
            if (ta_combiner_programs[i].samples > top->samples)
                top = &ta_combiner_programs[i];
        if (!top->samples) break;
        fprintf(stderr, "[COMBINER-PROGRAM] samples=%llu control=%08x shader=%08x final=%08x,%08x",
                (unsigned long long)top->samples, top->control, top->shader, top->final[0], top->final[1]);
        for (unsigned i = 0; i < (top->control & 255u) && i < 8; ++i)
            fprintf(stderr, " stage%u=%08x,%08x,%08x,%08x", i, top->stage[i][0],
                    top->stage[i][1], top->stage[i][2], top->stage[i][3]);
        fputc('\n', stderr);
        top->samples = 0;
    }
    memset(ta_combiner_programs, 0, sizeof(ta_combiner_programs));
    ta_combiner_dropped = 0;
}
"""


def instrument_timing(raw):
    raw = raw.replace(b"\r\n", b"\n")
    edits = (
        (b'#include "nv2a_combiner.h"', b'#include <stddef.h>\n#include "nv2a_combiner.h"\n' + COMBINER_PROFILE),
        (b'#include "kernel.h"', STATE + b'\n#include "kernel.h"'),
        (b"    return nv2a_vp_run(&s_gpu.vertex_program, inputs, output);", br"""    uint64_t begin = ta_gpu_time_begin(0, 127);
    int ok = nv2a_vp_run(&s_gpu.vertex_program, inputs, output);
    ta_gpu_time_end(0, begin);
    return ok;"""),
        (b"    *argb = nv2a_bc1_trilinear(&filter->sampler, u, v, lod);", br"""    uint64_t begin = ta_gpu_time_begin(1, 4095);
    *argb = nv2a_bc1_trilinear(&filter->sampler, u, v, lod);
    ta_gpu_time_end(1, begin);"""),
        (b"    unsigned count = nv2a_clip_triangle(vertices, bounds, clipped);", br"""    uint64_t begin_clip = ta_gpu_time_begin(2, 127);
    unsigned count = nv2a_clip_triangle(vertices, bounds, clipped);
    ta_gpu_time_end(2, begin_clip);"""),
        (b"    if (alpha_test && !fragment_compare(s_gpu.alpha_func, color >> 24, s_gpu.alpha_ref)) {",
         br"""    uint64_t output_start = ta_fragment_time_begin(6);
    if (alpha_test && !fragment_compare(s_gpu.alpha_func, color >> 24, s_gpu.alpha_ref)) {
        ta_gpu_time_end(6, output_start);"""),
        (b"    put_pixel(memory, bpp, x, y, color);",
         br"""    put_pixel(memory, bpp, x, y, color);
    ta_gpu_time_end(6, output_start);"""),
        (b"                    if (double_modulate) nv2a_rc_double_modulate(textures[0], diffuse, color);"
         b"\n                    else nv2a_rc_run(&s_gpu.combiner,textures,diffuse,specular,color);",
         br"""                    uint64_t combine_start = ta_fragment_time_begin(7);
                    if (double_modulate) nv2a_rc_double_modulate(textures[0], diffuse, color);
                    else nv2a_rc_run(&s_gpu.combiner,textures,diffuse,specular,color);
                    ta_gpu_time_end(7, combine_start);
                    if (combine_start) ta_combiner_sample(&s_gpu.combiner);"""),
        (b"void nv2a_pb_exec_report(void)\n{", b"void nv2a_pb_exec_report(void)\n{\n    ta_gpu_report();\n    ta_combiner_report();"),
    )
    for before, after in edits:
        if raw.count(before) != 1:
            raise ValueError(f"Unexpected timing anchor: {before!r}")
        raw = raw.replace(before, after)
    triangle = b"static void raster_triangle(const float a[2]"
    before = raw.rfind(triangle)
    if raw.count(triangle) != 2 or before < 0:
        raise ValueError("Unexpected raster definition")
    end = raw.index(b"\n}\n", before) + len(b"\n}\n")
    definition = raw[before:end]
    signature = definition.split(b"\n{", 1)[0]
    wrapper = signature + br"""
{
    unsigned kind = reciprocal_w ? 3 : 4;
    uint64_t begin = ta_gpu_time_begin(kind, 0);
    raster_triangle_timed(a, b, c, argb, uv, reciprocal_w, depth, zeta, colors);
    ta_gpu_time_end(kind, begin);
}
"""
    raw = (raw[:before] + definition.replace(b"raster_triangle(", b"raster_triangle_timed(", 1)
           + wrapper + raw[end:])

    batch = b"static void raster_batch(void)\n{"
    if raw.count(batch) != 1:
        raise ValueError("Unexpected batch definition")
    before = raw.index(batch)
    end = raw.index(b"\n}\n", before) + len(b"\n}\n")
    raw = (raw[:before] + raw[before:end].replace(b"raster_batch(", b"raster_batch_timed(", 1)
           + br"""
static void raster_batch(void)
{
    uint64_t begin = ta_gpu_time_begin(5, 0);
    raster_batch_timed();
    ta_gpu_time_end(5, begin);
}
""" + raw[end:])
    return raw.replace(b"#include <math.h>", b"#include <windows.h>\n#include <math.h>", 1)

SCAN_STATE = br"""
static uint64_t ta_push_ticks, ta_push_calls, ta_inventory_ticks, ta_inventory_samples;
static unsigned ta_inventory_calls;
enum { TA_METHOD_SLOTS = 2048, TA_METHOD_TOP = 8 };
static uint64_t ta_method_time[TA_METHOD_SLOTS];
static uint64_t ta_method_count[TA_METHOD_SLOTS];


static uint64_t ta_push_clock(void)
{
    LARGE_INTEGER value;
    QueryPerformanceCounter(&value);
    return (uint64_t)value.QuadPart;
}

static void ta_push_report_methods(void)
{
    unsigned slots[TA_METHOD_TOP] = {0};
    uint64_t ticks[TA_METHOD_TOP] = {0};
    for (unsigned slot = 0; slot < TA_METHOD_SLOTS; ++slot) {
        uint64_t value = ta_method_time[slot];
        for (unsigned place = 0; place < TA_METHOD_TOP; ++place) {
            if (value <= ticks[place]) continue;
            for (unsigned move = TA_METHOD_TOP - 1; move > place; --move) {
                ticks[move] = ticks[move - 1];
                slots[move] = slots[move - 1];
            }
            ticks[place] = value;
            slots[place] = slot;
            break;
        }
    }
    for (unsigned place = 0; place < TA_METHOD_TOP && ticks[place]; ++place) {
        unsigned slot = slots[place];
        fprintf(stderr, "[PUSH-METHOD] method=%04x calls=%llu ticks=%llu\n",
                slot * 4, (unsigned long long)ta_method_count[slot],
                (unsigned long long)ticks[place]);
    }
    memset(ta_method_time, 0, sizeof(ta_method_time));
    memset(ta_method_count, 0, sizeof(ta_method_count));
}
"""


def instrument_scan_timing(raw):
    raw = raw.replace(b"\r\n", b"\n")
    edits = (
        (b"static int s_exec_enabled = -1;", b"static int s_exec_enabled = -1;\n" + SCAN_STATE),
        (b"    note(subch, method);", br"""    uint64_t inventory_start = 0;
    if ((ta_inventory_calls++ & 1023u) == 0) inventory_start = ta_push_clock();
    note(subch, method);
    if (inventory_start) {
        ++ta_inventory_samples;
        ta_inventory_ticks += ta_push_clock() - inventory_start;
    }"""),
        (b"    if (s_exec_enabled) nv2a_pb_exec_method(subch, method, param);", br"""    if (s_exec_enabled) {
        uint64_t method_start = ta_push_clock();
        nv2a_pb_exec_method(subch, method, param);
        unsigned slot = method / 4;
        if (subch == 0 && slot < TA_METHOD_SLOTS) {
            ta_method_time[slot] += ta_push_clock() - method_start;
            ++ta_method_count[slot];
        }
    }"""),
        (b"    uint32_t consumed = nv2a_push_run(", b"    uint64_t push_start = ta_push_clock();\n    uint32_t consumed = nv2a_push_run("),
        (b"                                     65536, &stream, stream_read, stream_method);", br"""                                     65536, &stream, stream_read, stream_method);
    ++ta_push_calls;
    ta_push_ticks += ta_push_clock() - push_start;"""),
        (b"void nv2a_pb_scan_report(void)\n{", br"""void nv2a_pb_scan_report(void)
{
    LARGE_INTEGER frequency;
    QueryPerformanceFrequency(&frequency);
    fprintf(stderr, "[PUSH-TIME] hz=%llu clock=%llu total=%llu/%llu inventory=%u/%llu/%llu\n",
            (unsigned long long)frequency.QuadPart, (unsigned long long)ta_push_clock(),
            (unsigned long long)ta_push_calls, (unsigned long long)ta_push_ticks,
            ta_inventory_calls, (unsigned long long)ta_inventory_samples,
            (unsigned long long)ta_inventory_ticks);
    ta_push_report_methods();"""),
    )
    for before, after in edits:
        if raw.count(before) != 1:
            raise ValueError(f"Unexpected push timing anchor: {before!r}")
        raw = raw.replace(before, after)
    return b"#include <windows.h>\n" + raw
