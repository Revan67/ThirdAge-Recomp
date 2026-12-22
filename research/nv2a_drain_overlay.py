"""Diagnostic overlays for identifying the NV2A worker's current operation."""
from nv2a_draw_match import COMMON, NATIVE


def patch(raw, edits):
    newline = b"\r\n" if b"\r\n" in raw else b"\n"
    result = raw.replace(b"\r\n", b"\n")
    for before, after in edits:
        if result.count(before) != 1:
            raise ValueError(f"unexpected NV2A trace anchor: {before!r}")
        result = result.replace(before, after)
    return result.replace(b"\n", newline)


def instrument_layout(raw):
    return patch(raw, (
        (b"static DWORD WINAPI nv2a_ack_thread(LPVOID param)",
         b"""extern volatile uint32_t ta_nv2a_method, ta_nv2a_method_get, ta_nv2a_method_active;
static volatile uint32_t ta_nv2a_phase, ta_nv2a_tick, ta_nv2a_begin, ta_nv2a_end;
static volatile uint32_t ta_nv2a_returned, ta_nv2a_iterations;

static DWORD WINAPI nv2a_ack_thread(LPVOID param)"""),
        (b"        for (size_t i = 0; i < sizeof(NV2A_ACK)",
         b"""        ++ta_nv2a_iterations;
        ta_nv2a_phase = 1;
        for (size_t i = 0; i < sizeof(NV2A_ACK)"""),
        (b"                uint32_t consumed = nv2a_pb_consume(old_get, submitted);",
         b"""                ta_nv2a_begin = old_get;
                ta_nv2a_end = submitted;
                ta_nv2a_tick = GetTickCount();
                ta_nv2a_phase = 2;
                uint32_t consumed = nv2a_pb_consume(old_get, submitted);
                ta_nv2a_returned = consumed;
                ta_nv2a_phase = 3;"""),
        (b"        fence_mirrors_tick(pattern_trace_enabled);",
         b"""        ta_nv2a_phase = 4;
        fence_mirrors_tick(pattern_trace_enabled);
        ta_nv2a_phase = 5;"""),
        (b"        Sleep(0);  /* yield; the waiter is spinning on another core */",
         b"""        ta_nv2a_phase = 6;
        Sleep(0);  /* yield; the waiter is spinning on another core */"""),
        (b"    for (i = 0; i < 400 && esp; i++) {",
         br"""    fprintf(stderr, "[NV2A-DRAIN] phase=%u age_ms=%u iterations=%u begin=%08X end=%08X returned=%08X active=%u method=%04X method_get=%08X\n",
            ta_nv2a_phase, (unsigned)(GetTickCount() - ta_nv2a_tick), ta_nv2a_iterations,
            ta_nv2a_begin, ta_nv2a_end, ta_nv2a_returned,
            ta_nv2a_method_active, ta_nv2a_method, ta_nv2a_method_get);
    for (i = 0; i < 400 && esp; i++) {"""),
    ))


def instrument_scan(raw):
    return patch(raw, (
        (b"static void stream_method(void *context",
         b"""volatile uint32_t ta_nv2a_method, ta_nv2a_method_get, ta_nv2a_method_active;

static void stream_method(void *context"""),
        (b"    if (s_exec_enabled) nv2a_pb_exec_method(subch, method, param);",
         b"""    if (s_exec_enabled) {
        ta_nv2a_method = method;
        ta_nv2a_method_get = stream->get;
        ta_nv2a_method_active = 1;
        nv2a_pb_exec_method(subch, method, param);
        ta_nv2a_method_active = 0;
    }"""),
    ))


def instrument_geometry(raw):
    return patch(raw, (
        (b"static void raster_batch(void)\n{",
         COMMON + b"""static uint32_t ta_depth_methods[26];
static unsigned ta_geo_draws, ta_geo_vp, ta_geo_combiner;
static unsigned ta_geo_skin, ta_geo_projective, ta_geo_incomplete, ta_geo_heuristic;

static void raster_batch(void)
{"""),
        (b"    static uint32_t semaphore_handle, semaphore_offset;",
         b"""    static uint32_t semaphore_handle, semaphore_offset;
    static const uint32_t tracked_methods[] = {
        0x030c, 0x0354, 0x035c, 0x0394, 0x0398, 0x1d78,
        0x0af0, 0x0af4, 0x0af8, 0x0afc, 0x0214, 0x0208,
        0x1b14, 0x0308, 0x039c, 0x03a0, 0x02a4, 0x029c, 0x0314, 0x0304,
        0x0300, 0x033c, 0x0340, 0x0344, 0x0348, 0x0350
    };
    if (subch == 0) {
        for (unsigned i = 0; i < sizeof(tracked_methods) / sizeof(tracked_methods[0]); ++i)
            if (method == tracked_methods[i]) ta_depth_methods[i] = param;
    }"""),
        (b"    s_gpu.combiner_ready=nv2a_rc_valid(&s_gpu.combiner);",
         b"""    ++ta_geo_draws;""" + NATIVE + b"""
    s_gpu.combiner_ready=nv2a_rc_valid(&s_gpu.combiner);"""),
        (b"    if(s_gpu.combiner.configured && !s_gpu.combiner_ready) {",
         b"""    if(s_gpu.combiner.configured && !s_gpu.combiner_ready) {
        ++ta_geo_combiner;"""),
        (b"            s_gpu.batches_untransformed++;\n            return;",
         b"""            ++ta_geo_vp;
            s_gpu.batches_untransformed++;
            return;"""),
        (b"    } else if (!fixed_position_ready() && !normalized && !batch_is_screen_space()) {",
         b"""    } else if (!fixed_position_ready() && !normalized && !batch_is_screen_space()) {
        if (!s_gpu.transform_mode_known || (s_gpu.transform_mode & 3u) != 0)
            ++ta_geo_heuristic;
        else if (s_gpu.skin_mode)
            ++ta_geo_skin;
        else if (s_gpu.composite_written != 0xffffu || (s_gpu.viewport_written & 3u) != 3u)
            ++ta_geo_incomplete;
        else
            ++ta_geo_projective;"""),
        (b"void nv2a_pb_exec_report(void)\n{",
         br"""void nv2a_pb_exec_report(void)
{
    fprintf(stderr, "[NV2A-GEOMETRY] batches=%u vp=%u combiner=%u skin=%u projective=%u incomplete=%u heuristic=%u\n",
            ta_geo_draws, ta_geo_vp, ta_geo_combiner, ta_geo_skin,
            ta_geo_projective, ta_geo_incomplete, ta_geo_heuristic);"""),
    ))
