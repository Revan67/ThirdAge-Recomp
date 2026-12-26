"""Build the separate gameplay candidate with the verified VP publication hook."""
import argparse
from pathlib import Path
import subprocess


def prepare_audio(root, original, apu_source, args):
    newline = b"\r\n" if b"\r\n" in original else b"\n"
    old = newline.join((
        b"loc_0021F946: ;",
        b"    MEM32(-25032700) = edi;",
        b"    ecx = ebp + -8;",
        b"    MEM32(-25032696) = esi;",
    ))
    new = newline.join((
        b"loc_0021F946: ;",
        b"    if (g_apu_state) {",
        b"        mcpx_apu_vp_bind_sample_page(g_apu_state, edi, esi, MEM32(ebp + 0xc));",
        b"    } else {",
        b"        MEM32(-25032700) = edi;",
        b"        MEM32(-25032696) = esi;",
        b"    }",
        b"    ecx = ebp + -8;",
    ))
    include = b"#include <math.h>"
    declarations = newline.join((
        include,
        b"#include <stdio.h>",
        b"#include <stdlib.h>",
        b"extern struct MCPXAPUState *g_apu_state;",
        b"extern void mcpx_apu_vp_bind_sample_page(struct MCPXAPUState *, uint32_t, uint32_t, uint32_t);",
    ))
    if original.count(old) != 1 or original.count(include) != 1:
        raise SystemExit("Unexpected generated source. Check the guest publication site before building.")
    candidate = original.replace(old, new).replace(include, declarations)
    if args.trace_gp_publication:
        site = newline.join((b"    MEM32(ebx) = eax;", b"", b"loc_0021E8AE: ;"))
        if candidate.count(site) != 1:
            raise SystemExit("Unexpected command-3 publication site.")
        probe = newline.join((
            b"    MEM32(ebx) = eax;",
            b"    if (eax == 3 && getenv(\"THIRDAGE_GP_PUBLICATION_TRACE\")) {",
            b"        uint32_t owner = MEM32(0x225428u);",
            b"        uint32_t owner_pa = MEM32(0x22542Cu);",
            b"        uint32_t owner_size = MEM32(0x225430u);",
            b"        uint32_t table = MEM32(0x225438u);",
            b"        uint32_t table_pa = MEM32(0x22543Cu);",
            b"        uint32_t table_size = MEM32(0x225440u);",
            b"        fprintf(stderr, \"[GP-PUBLISH] slot=%08X scratch=%08X/%08X/%X table=%08X/%08X/%X\\n\",",
            b"                ebx, owner, owner_pa, owner_size, table, table_pa, table_size);",
            b"        if ((uint64_t)owner + 0x810u == ebx && table >= 0x80000000u &&",
            b"            table <= 0x83FFFFE0u && table_size >= 32u) {",
            b"            for (uint32_t i = 0; i < 4; ++i) {",
            b"                fprintf(stderr, \"[GP-PUBLISH] sge[%u]=%08X/%08X\\n\",",
            b"                        i, MEM32(table + 8 * i), MEM32(table + 8 * i + 4));",
            b"            }",
            b"        }",
            b"    }",
            b"",
            b"loc_0021E8AE: ;",
        ))
        if args.shadow_gp_load:
            shadow = newline.join((
                b"    if (eax == 3 && ebx != 0x804D0810u && getenv(\"THIRDAGE_GP_SHADOW_LOAD\")) {",
                b"        const uint32_t owner = MEM32(0x225428u), pa = MEM32(0x22542Cu);",
                b"        const uint32_t table = MEM32(0x225438u), table_pa = MEM32(0x22543Cu);",
                b"        const uint32_t gp_table = MEM32(0xFE802040u);",
                b"        const uint32_t gp_limit = MEM32(0xFE8020D4u);",
                b'        fprintf(stderr, "[GP-BINDING] slot=%08X record=%08X table=%08X max_sge=%u\\n",',
                b"                ebx, table_pa, gp_table, gp_limit);",
                b"        const uint32_t want[] = {0, 0x4E0, 0x1B98, 0x678, 3, 0};",
                b"        uint32_t snapshot[(0x3578 - 0x800) / 4];",
                b"        int stable = owner >= 0x80000000u && owner <= 0x83FFC000u &&",
                b"            (uint64_t)owner + 0x810u == ebx && MEM32(0x225430u) == 0xC000u &&",
                b"            pa <= 0x3FFC000u && !(pa & 0xFFFu) &&",
                b"            table >= 0x80000000u && table <= 0x83FFEFA0u &&",
                b"            MEM32(0x225440u) == 0x1060u && gp_table == table_pa && gp_limit >= 3 && gp_limit < 524;",
                b"        if (stable) {",
                b"            for (uint32_t i = 0; i < 4; ++i)",
                b"                stable &= MEM32(table + 8*i) == pa + 0x1000*i && !MEM32(table + 8*i + 4);",
                b"        }",
                b"        if (stable) {",
                b"            for (uint32_t i = 0; i < sizeof(snapshot)/4; ++i)",
                b"                snapshot[i] = MEM32(owner + 0x800 + 4*i);",
                b"            for (uint32_t i = 0; i < sizeof(snapshot)/4; ++i)",
                b"                stable &= snapshot[i] == MEM32(owner + 0x800 + 4*i);",
                b"            for (uint32_t i = 0; i < 4; ++i)",
                b"                stable &= MEM32(table + 8*i) == pa + 0x1000*i && !MEM32(table + 8*i + 4);",
                b"            stable &= owner == MEM32(0x225428u) && pa == MEM32(0x22542Cu) &&",
                b"                MEM32(0x225430u) == 0xC000u && table == MEM32(0x225438u) &&",
                b"                table_pa == MEM32(0x22543Cu) && MEM32(0x225440u) == 0x1060u &&",
                b"                gp_table == MEM32(0xFE802040u) && gp_limit == MEM32(0xFE8020D4u);",
                b"        }",
                b"        if (stable && !memcmp(snapshot, want, sizeof(want))) {",
                b"            TaAudioResource state = {0};",
                b"            const unsigned char *bytes = (const unsigned char *)snapshot;",
                b"            ta_audio_new_session(&state, 1, ebx);",
                b"            enum TaAudioResult result = ta_audio_stage(&state, 1, ebx, snapshot,",
                b"                bytes + 0x18, 0x1380, bytes + 0x1398, 0x19E0);",
                b'            const char *path = getenv("THIRDAGE_GP_SHADOW_CAPTURE");',
                b'            if (result == TA_AUDIO_STAGED && path && *path) {',
                b'                FILE *capture = fopen(path, "wbx");',
                b'                int written = 0;',
                b'                if (capture) {',
                b'                    written = fwrite(snapshot, sizeof(snapshot), 1, capture) == 1;',
                b'                    if (fclose(capture)) written = 0;',
                b'                }',
                b'                fprintf(stderr, "[GP-SHADOW-CAPTURE] written=%d bytes=%u\\n",',
                b'                        written, (unsigned)sizeof(snapshot));',
                b'            }',
                b"            fprintf(stderr, \"[GP-SHADOW] slot=%08X result=%d P-words=%u X-words=%u\\n\",",
                b"                    ebx, result, state.program_words, result == TA_AUDIO_STAGED ? snapshot[3] : 0);",
                b"        } else {",
                b"            fprintf(stderr, \"[GP-SHADOW] slot=%08X snapshot rejected\\n\", ebx);",
                b"        }",
                b"    }",
                b"",
                b"loc_0021E8AE: ;",
            ))
            probe = probe.replace(b"loc_0021E8AE: ;", shadow)
            candidate = candidate.replace(include, include + newline + b'#include "audio_resource_model.h"')

        candidate = candidate.replace(site, probe)
    if args.trace_feedback_voice:
        sites = {
            b"loc_00221D32: ;": (
                b'    if (getenv("THIRDAGE_FEEDBACK_VOICE_TRACE")) {',
                b'        uint32_t fmt = MEM32(edi + 0x70);',
                b'        uint32_t desc = MEM32(edi + 0x80);',
                b'        fprintf(stderr, "[VP-FEEDBACK] voice=%08X index=%X tag=%X stride=%X owner=%08X\\n",',
                b'                edi, MEM32(desc + 0xD4), (unsigned)MEM16(fmt + 0xC),',
                b'                eax, MEM32(0x225418u));',
                b'    }',
            ),
            b"loc_00221663: ;": (
                b'    if (eax == 0x7FFu && getenv("THIRDAGE_FEEDBACK_VOICE_TRACE"))',
                b'        fprintf(stderr, "[VP-FEEDBACK] voice=%08X slot=7FF offset=%03X buffer=%08X\\n",',
                b'                esi, ecx, MEM32(MEM32(esi + 0x80) + 0xBC));',
            ),
        }
        for site, lines in sites.items():
            if candidate.count(site) != 1:
                raise SystemExit("Unexpected feedback voice site.")
            candidate = candidate.replace(site, newline.join((site, *lines)))
    if args.locked_gp_snapshot:
        guard = (root / "research/gp_writer_guard.h").read_bytes()
        tracking = newline.join((
            include,
            guard.replace(b"#pragma once", b""),
            b"/* High 32 bits count writer boundaries; low 32 bits count active writers. */",
            b"static volatile long long ta_gp_writer_state;",
        ))
        candidate = candidate.replace(include, tracking)
        # Wrap complete guest routines, including all early returns. This
        # tracks overlap and excludes writers only during the final bounded copy.
        for address in (0x22369D, 0x223917, 0x2237A5, 0x222CD5, 0x222D88, 0x222E02):
            name = f"sub_{address:08X}".encode()
            site = b"void " + name + b"(void)"
            body = name + b"_gp_writer"
            if candidate.count(site) != 1:
                raise SystemExit("Unexpected GP writer entry.")
            candidate = candidate.replace(site, newline.join((
                b"static void " + body + b"(void);",
                site,
                b"{",
                b"    while (!ta_gp_writer_try_enter(&ta_gp_writer_state)) _mm_pause();",
                b"    __try { " + body + b"(); }",
                b"    __finally { ta_gp_writer_leave(&ta_gp_writer_state); }",
                b"}",
                b"static void " + body + b"(void)",
            )))
    apu_original = None
    if args.locked_gp_snapshot:
        marker = b"        if (stable && !memcmp(snapshot, want, sizeof(want))) {"
        if candidate.count(marker) != 1:
            raise SystemExit("Unexpected GP snapshot site.")
        probe = newline.join((
            b"        uint64_t epoch = 0;",
            b"        if (stable) {",
            b"            uint8_t device[sizeof(snapshot)];",
            b'            const char *bundle_path = getenv("THIRDAGE_GP_PAIRED_CAPTURE");',
            b"            uint8_t paired[0x5000];",
            b"            const uint32_t ring_owner = MEM32(0x225448u);",
            b"            const uint32_t ring_physical = MEM32(0x22544Cu);",
            b"            const uint32_t ring_size = MEM32(0x225450u);",
            b"            int bundle = bundle_path && *bundle_path;",
            b'            const char *command_path = getenv("THIRDAGE_GP_COMMAND_CAPTURE");',
            b"            int command = !bundle && ((command_path && *command_path) || getenv(\"THIRDAGE_GP_COMMAND_EXEC\"));",
            b"            int ring_valid = ring_owner >= 0x80000000u &&",
            b"                ring_physical <= 0x3FED000u && ring_size == 0x13000u;",
            b"            int same_view = (!bundle || ring_valid) && thirdage_gp_lock_snapshot(g_apu_state, gp_table, gp_limit,",
            b"                owner, pa, device, bundle ? ring_physical + 0x10000u : 0,",
            b"                bundle || command ? paired : NULL, &epoch,",
     b"                command ? &ta_gp_writer_state : NULL, writer, NULL, NULL, 0, table);",
            b"            int same_bytes = same_view && !memcmp(device, snapshot, sizeof(device));",
            b'            fprintf(stderr, "[GP-LOCKED] slot=%08X view=%d bytes=%d epoch=%llu\\n",',
            b"                    ebx, same_view, same_bytes, (unsigned long long)epoch);",
            b"            if (same_bytes && ((command && command_path && *command_path) || (bundle && ring_owner == MEM32(0x225448u) &&",
            b"                ring_physical == MEM32(0x22544Cu) && ring_size == MEM32(0x225450u)))) {",
            b'                FILE *capture = fopen(bundle ? bundle_path : command_path, "wbx");',
            b"                int written = 0;",
            b"                if (capture) {",
            b"                    written = fwrite(device, sizeof(device), 1, capture) == 1 &&",
            b"                        fwrite(paired, bundle ? sizeof(paired) : 0x2000, 1, capture) == 1;",
            b"                    if (fclose(capture)) written = 0;",
            b"                }",
            b'                fprintf(stderr, "[GP-PAIRED] slot=%08X written=%d\\n", ebx, written);',
            b"            }",
            b"            stable = same_bytes;",
            b"        }",
            marker,
        ))
        declaration = b"extern bool thirdage_gp_lock_snapshot(struct MCPXAPUState *, uint32_t, uint32_t, uint32_t, uint32_t, uint8_t *, uint32_t, uint8_t *, uint64_t *, volatile long long *, uint64_t, const struct TaAudioResource *, const uint8_t *, uint64_t, uint32_t);"
        entry = b'    if (eax == 3 && ebx != 0x804D0810u && getenv("THIRDAGE_GP_SHADOW_LOAD")) {'
        if candidate.count(entry) != 1:
            raise SystemExit("Unexpected GP owner observation entry.")
        candidate = candidate.replace(entry, entry + newline +
            b"        const uint64_t writer = ta_gp_writer_read(&ta_gp_writer_state);")
        candidate = candidate.replace(marker, probe).replace(include, include + newline + b"#include <stdbool.h>" + newline + b"struct MCPXAPUState; struct TaAudioResource;" + newline + declaration)
        staged = b"                bytes + 0x18, 0x1380, bytes + 0x1398, 0x19E0);"
        if candidate.count(staged) != 1:
            raise SystemExit("Unexpected GP staging boundary.")
        verify = newline.join((
            staged,
            b"            if (result == TA_AUDIO_STAGED) {",
            b"                uint8_t current[sizeof(snapshot)];",
            b"                uint64_t current_epoch = 0;",
            b"                int valid = thirdage_gp_lock_snapshot(g_apu_state, gp_table, gp_limit,",
            b"                    owner, pa, current, 0, NULL, &current_epoch, &ta_gp_writer_state, writer,",
            b"                    &state, (const uint8_t *)snapshot, epoch, table);",
            b"                int unchanged = valid && current_epoch == epoch &&",
            b"                    !memcmp(current, snapshot, sizeof(current)) &&",
            b"                    owner == MEM32(0x225428u) && pa == MEM32(0x22542Cu) &&",
            b"                    MEM32(0x225430u) == 0xC000u && table == MEM32(0x225438u) &&",
            b"                    table_pa == MEM32(0x22543Cu) && MEM32(0x225440u) == 0x1060u;",
            b"                const uint64_t current_writer = ta_gp_writer_read(&ta_gp_writer_state);",
            b"                const int guest_unchanged = !(uint32_t)writer && current_writer == writer;",
            b"                unchanged &= guest_unchanged;",
            b'                fprintf(stderr, "[GP-WRITERS] start=%016llX end=%016llX unchanged=%d\\n",',
            b"                        (unsigned long long)writer, (unsigned long long)current_writer, guest_unchanged);",
            b"                if (!unchanged) result = TA_AUDIO_STALE;",
            b'                fprintf(stderr, "[GP-REVALIDATE] slot=%08X epoch=%llu current=%llu unchanged=%d installed=%d\\n",',
            b"                        ebx, (unsigned long long)epoch, (unsigned long long)current_epoch, unchanged, valid);",
            b"            }",
        ))
        candidate = candidate.replace(staged, verify)
        update_write = b"    MEM32(eax) = ebx;" + newline + b"    MEM32(eax + 8) = esi;" + newline + b"    MEM32(eax + 0xC) = edx;" + newline + b"    MEM32(eax + 0x10) = 2;"
        if candidate.count(update_write) != 1:
            raise SystemExit("Unexpected GP command-2 publication site.")
        candidate = candidate.replace(update_write, newline.join((
            b"    while (!ta_gp_writer_try_enter(&ta_gp_writer_state)) _mm_pause();",
            b"    __try {",
            update_write,
            b"    } __finally { ta_gp_writer_leave(&ta_gp_writer_state); }",
        )))
        apu_original = apu_source.read_bytes()
        frame = b"    vp_capture_once(d,mixbins);"
        if apu_original.count(frame) != 1:
            raise SystemExit("Unexpected APU frame marker.")
        apu_candidate = apu_original.replace(frame,
            b"    thirdage_gp_report_private_image(d, mixbins);\n" + frame)
        apu_candidate = (b"struct MCPXAPUState;\n"
                         b"static void thirdage_gp_report_private_image(struct MCPXAPUState *, float [32][32]);\n"
                         + apu_candidate)
        model = (root / "src/audio_resource_model.h").read_bytes()
        writeback = (root / "src/audio_command_writeback.h").read_bytes()
        overlay = (model.replace(b"#pragma once", b"") + b"\n"
                   + writeback.replace(b"#pragma once", b"") + b"\n"
                   + b'#include "apu_dsp_physical_map.h"\n'
                   + b"".join(b'#include "' + b"../../tests/dsp_interpreter/" + name.encode() + b'"\n'
                              for name in ("offline_probe.h", "dma_timeline.h", "vp_shadow_conversion.h"))
                   + (root / "research/gp_command_private_replay.h").read_bytes()
                   + (root / "research/gp_binding_snapshot.h").read_bytes().replace(
                       b'#include "../../../research/gp_command_live_frame.h"',
                       (root / "research/gp_command_live_frame.h").read_bytes()))
    return candidate, apu_original, (apu_candidate + b"\n" + guard.replace(b"#pragma once", b"") + b"\n" + overlay if apu_original is not None else None)


def prepare_event_clear(proposed, bridge_original):
    start = proposed.index(b"void sub_001986C0(void)")
    end = proposed.index(b"void sub_00198740(void)", start)
    clear = b"    MEM32(eax + 0x1DC0) = 0;"
    assert proposed[start:end].count(clear) == 1
    declaration = b"#include <stdint.h>\nextern void thirdage_clear_vblank_event(uint32_t);\n"
    proposed = (declaration + proposed[:start] +
                proposed[start:end].replace(clear, b"    thirdage_clear_vblank_event(eax + 0x1DBCu);") +
                proposed[end:])
    bridge_eol = b"\r\n" if b"\r\n" in bridge_original else b"\n"
    bridge_candidate = bridge_original.replace(b"\r\n", b"\n")
    clear_anchor = b"static void bridge_KeSetEvent(void)"
    if bridge_candidate.count(clear_anchor) != 1:
        raise SystemExit("Unexpected KeSetEvent entry.")
    bridge_candidate = bridge_candidate.replace(clear_anchor, br"""
static SRWLOCK thirdage_vblank_event_lock = SRWLOCK_INIT;
volatile LONG thirdage_transition_capture;

void thirdage_clear_vblank_event(uint32_t object)
{
    if (object != 0x0023824Cu || !getenv("THIRDAGE_MIRROR_EVENT_CLEAR")) {
        BRIDGE_MEM32(object + 4u) = 0;
    } else {
        AcquireSRWLockExclusive(&thirdage_vblank_event_lock);
        BRIDGE_MEM32(object + 4u) = 0;
        HANDLE h = ke_shadow_lookup(object);
        BOOL reset = h ? ResetEvent(h) : FALSE;
        ReleaseSRWLockExclusive(&thirdage_vblank_event_lock);
        fprintf(stderr, "[EREGION-EVENT] clear handle=%p reset=%d\n", h, reset);
    }
    const char *input = getenv("THIRDAGE_DIAGNOSTIC_A_FILE");
    if (input && GetFileAttributesA(input) != INVALID_FILE_ATTRIBUTES)
        InterlockedCompareExchange(&thirdage_transition_capture, 1, 0);
}

""" + clear_anchor)
    for before, after in (
        (b"    if (h)\n        g_eax = (uint32_t)SetEvent(h);\n    else\n        g_eax = 0;", br"""    const int trace = guest_va == 0x0023824Cu && getenv("THIRDAGE_EVENT_TRACE");
    LARGE_INTEGER signal_begin = {0}, signal_end = {0};
    const int mirror = guest_va == 0x0023824Cu && getenv("THIRDAGE_MIRROR_EVENT_CLEAR");
    if (mirror)
        AcquireSRWLockExclusive(&thirdage_vblank_event_lock);
    if (trace)
        QueryPerformanceCounter(&signal_begin);
    if (h)
        g_eax = (uint32_t)SetEvent(h);
    else
        g_eax = 0;
    if (mirror)
        ReleaseSRWLockExclusive(&thirdage_vblank_event_lock);
    if (trace && h) {
        QueryPerformanceCounter(&signal_end);
        fprintf(stderr, "[EREGION-EVENT] set begin=%lld end=%lld handle=%p result=%08X\n",
                signal_begin.QuadPart, signal_end.QuadPart, h, g_eax);
    }"""),
        (b"    g_eax = (uint32_t)xbox_KeWaitForSingleObject(\n"
         b"        h, wait_reason, wait_mode,\n"
         b"        (BOOLEAN)alertable, XBOX_TO_NATIVE(timeout_ptr));", br"""    const int trace = object == 0x0023824Cu && getenv("THIRDAGE_EVENT_TRACE");
    LARGE_INTEGER wait_begin = {0}, wait_end = {0};
    if (trace)
        QueryPerformanceCounter(&wait_begin);
    g_eax = (uint32_t)xbox_KeWaitForSingleObject(
        h, wait_reason, wait_mode,
        (BOOLEAN)alertable, XBOX_TO_NATIVE(timeout_ptr));
    if (trace) {
        QueryPerformanceCounter(&wait_end);
        fprintf(stderr, "[EREGION-EVENT] wait begin=%lld end=%lld handle=%p status=%08X\n",
                wait_begin.QuadPart, wait_end.QuadPart, h, g_eax);
    }"""),
    ):
        if bridge_candidate.count(before) != 1:
            raise SystemExit("Unexpected Eregion event trace anchor.")
        bridge_candidate = bridge_candidate.replace(before, after)
    return proposed, bridge_candidate.replace(b"\n", bridge_eol)


def main():
    # Only the standalone diagnostic instruments input and graphics.
    from nv2a_pixel_provenance import instrument_pixels
    from nv2a_render_timing import instrument_timing, instrument_scan_timing
    from native_input_replay_overlay import instrument_input
    from nv2a_drain_overlay import instrument_layout, instrument_scan, instrument_geometry

    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--cmake", default="cmake")
    parser.add_argument("--trace-gp-publication", action="store_true")
    parser.add_argument("--shadow-gp-load", action="store_true")
    parser.add_argument("--trace-feedback-voice", action="store_true")
    parser.add_argument("--locked-gp-snapshot", action="store_true")
    parser.add_argument("--disable-actor-lift", type=Path)
    parser.add_argument("--tutorial-event-registered-lift", type=Path)
    parser.add_argument("--tutorial-register-event-lift", type=Path)
    parser.add_argument("--trace-nv2a-drain", action="store_true")
    parser.add_argument("--diagnostic-input", action="store_true")
    parser.add_argument("--trace-nv2a-pixels", action="store_true")
    parser.add_argument("--trace-nv2a-timing", action="store_true")
    parser.add_argument("--trace-nv2a-geometry", action="store_true")
    parser.add_argument("--trace-eregion-matrix", action="store_true")
    parser.add_argument("--trace-eregion-transfer", action="store_true")
    parser.add_argument("--capture-presented-frames", action="store_true")
    parser.add_argument("--trace-encounter-values", action="store_true")
    parser.add_argument("--trace-encounter-start", action="store_true")
    parser.add_argument("--trace-combat-manager", action="store_true")
    parser.add_argument("--trace-combat-wipe", action="store_true")
    parser.add_argument("--trace-combat-wipe-event", action="store_true")
    parser.add_argument("--eregion-enc-template-entry", action="store_true")
    args = parser.parse_args()
    if args.shadow_gp_load and not args.trace_gp_publication:
        parser.error("--shadow-gp-load requires --trace-gp-publication")
    if args.locked_gp_snapshot and not args.shadow_gp_load:
        parser.error("--locked-gp-snapshot requires --shadow-gp-load")
    root = Path(__file__).resolve().parents[1]
    source = root / "src/recomp/gen/recomp_0013.c"
    original = source.read_bytes()
    newline = b"\r\n" if b"\r\n" in original else b"\n"
    apu_source = root / "vendor/xboxrecomp/src/apu/apu_dsp.c"
    candidate, apu_original, apu_candidate = prepare_audio(root, original, apu_source, args)
    actor_files = {}
    if args.disable_actor_lift:
        lift = args.disable_actor_lift.read_bytes()
        entry = b"void sub_001B2E20(void)"
        if lift.count(entry) != 1:
            raise SystemExit("Expected the single DisableActor lift.")
        body = lift[lift.index(entry):].strip()
        if not body.endswith(b"}") or not b"loc_001B2E20:" in body:
            raise SystemExit("Incomplete DisableActor lift.")
        boundary = b"    g_current_guest_function = 0x001B2E20u;"
        if body.count(boundary) != 1:
            raise SystemExit("Expected the DisableActor entry marker.")
        body = body.replace(boundary, boundary + b"\n" + b"""
    static int reported;
    if (!reported) {
        reported = 1;
        fprintf(stderr, "[DISABLE-ACTOR] entered 001B2E20\\n");
    }
""".strip(b"\n"))
        gen = root / "src/recomp/gen"
        chunk = gen / "recomp_0011.c"
        dispatch = gen / "recomp_dispatch.c"
        old_chunk, table = chunk.read_bytes(), dispatch.read_bytes()
        anchor = b"    { 0x001B33A0u, (recomp_func_t)sub_001B33A0 },"
        size = b"static const size_t g_recomp_table_size = 14092;"
        if entry in old_chunk or b"0x001B2E20u" in table or table.count(anchor) != 1 or table.count(size) != 1:
            raise SystemExit("Unexpected generated DisableActor dispatch geometry.")
        new_table = table.replace(b"typedef void (*recomp_func_t)(void);",
            b"extern void sub_001B2E20(void);\n\ntypedef void (*recomp_func_t)(void);")
        new_table = new_table.replace(anchor, b"    { 0x001B2E20u, (recomp_func_t)sub_001B2E20 },\n" + anchor)
        new_table = new_table.replace(size,
            b"static const size_t g_recomp_table_size = sizeof(g_recomp_table) / sizeof(g_recomp_table[0]);")
        actor_files = {
            chunk: (old_chunk, old_chunk + b'\n#include <stdio.h>\n' + body + b"\n"),
            dispatch: (table, new_table),
        }
    for lift_path, address, end, label in (
        (args.tutorial_event_registered_lift, b"001B2530", b"001B2870", b"TUTORIAL-EVENT-REGISTERED"),
        (args.tutorial_register_event_lift, b"001B2870", b"001B2BB0", b"TUTORIAL-REGISTER-EVENT"),
    ):
        if lift_path is None:
            continue
        gen = root / "src/recomp/gen"
        chunk = gen / "recomp_0011.c"
        dispatch = gen / "recomp_dispatch.c"
        original_chunk, proposed = actor_files[chunk] if chunk in actor_files else (chunk.read_bytes(), None)
        original_table, table = actor_files[dispatch] if dispatch in actor_files else (dispatch.read_bytes(), None)
        proposed = original_chunk if proposed is None else proposed
        table = original_table if table is None else table

        lift = lift_path.read_bytes().replace(b"\r\n", b"\n")
        entry = b"void sub_" + address + b"(void)"
        boundary = b"    g_current_guest_function = 0x" + address + b"u;"
        if (lift.count(entry) != 1 or b"Original: 0x" + address + b" - 0x" + end not in lift):
            raise SystemExit(f"Unexpected Tutorial callback range for {address.decode()}.")
        body = lift[lift.index(entry):].strip()
        if (not body.endswith(b"}") or body.count(boundary) != 1 or
                b"loc_" + address + b":" not in body or b"loc_" + end + b":" in body or entry in proposed):
            raise SystemExit(f"Unexpected Tutorial lift for {address.decode()}.")
        body = body.replace(boundary, boundary + br"""
    static _Thread_local unsigned reports;
    if (reports < 8) {
        ++reports;
        fprintf(stderr, "[""" + label + br"""] caller=%08X context=%08X\n",
                MEM32(esp), MEM32(esp + 4u));
    }
""")
        anchor = b"    { 0x001B2E20u, (recomp_func_t)sub_001B2E20 },"
        if anchor not in table:
            anchor = b"    { 0x001B33A0u, (recomp_func_t)sub_001B33A0 },"
        declaration = b"typedef void (*recomp_func_t)(void);"
        if table.count(anchor) != 1 or table.count(declaration) != 1 or b"0x" + address + b"u" in table:
            raise SystemExit(f"Unexpected Tutorial dispatch geometry for {address.decode()}.")
        table = table.replace(declaration, b"extern " + entry + b";\n\n" + declaration)
        row = b"    { 0x" + address + b"u, (recomp_func_t)sub_" + address + b" },\n"
        table = table.replace(anchor, row + anchor)
        table = table.replace(b"static const size_t g_recomp_table_size = 14092;",
                              b"static const size_t g_recomp_table_size = sizeof(g_recomp_table) / sizeof(g_recomp_table[0]);")
        actor_files[chunk] = (original_chunk, proposed + b"\n#include <stdio.h>\n" + body + b"\n")
        actor_files[dispatch] = (original_table, table)
    if args.eregion_enc_template_entry:
        gen = root / "src/recomp/gen"
        chunk = gen / "recomp_0011.c"
        dispatch = gen / "recomp_dispatch.c"
        chunk_original, chunk_candidate = actor_files.get(chunk, (None, None))
        table_original, table_candidate = actor_files.get(dispatch, (None, None))
        if chunk_original is None:
            chunk_original = chunk_candidate = chunk.read_bytes()
        if table_original is None:
            table_original = table_candidate = dispatch.read_bytes()
        chunk_candidate = chunk_candidate.replace(b"\r\n", b"\n")
        first = b"loc_001B7E67: ;\n" + b"    /* int3: debug-trap slide byte, stepped over */\n" * 9
        after = b"\n}\n\n/**\n * sub_001B7EF0"
        if chunk_candidate.count(first) != 1 or chunk_candidate.count(after) != 1:
            raise SystemExit("Unexpected GetActiveEncTemplateID boundaries.")
        begin = chunk_candidate.index(first) + len(first)
        end = chunk_candidate.index(after, begin)
        body = chunk_candidate[begin:end]
        if not body.startswith(b"    PUSH32(esp, ebx);\n    ebx = MEM32(esp + 8);"):
            raise SystemExit("Unexpected GetActiveEncTemplateID entry.")
        entry = br"""
void sub_001B7E70(void)
{
    g_current_guest_function = 0x001B7E70u;
    uint32_t _fa = 0, _fb = 0;
    int32_t _fas = 0, _fbs = 0;
    (void)_fa; (void)_fb; (void)_fas; (void)_fbs;
""" + body + b"\n}\n"
        anchor = b"    { 0x001B7EF0u, (recomp_func_t)sub_001B7EF0 },"
        if table_candidate.count(anchor) != 1 or b"0x001B7E70u" in table_candidate:
            raise SystemExit("Unexpected encounter callback dispatch table.")
        table_candidate = table_candidate.replace(anchor, b"    { 0x001B7E70u, (recomp_func_t)sub_001B7E70 },\n" + anchor)
        table_candidate = table_candidate.replace(b"typedef void (*recomp_func_t)(void);",
            b"extern void sub_001B7E70(void);\n\ntypedef void (*recomp_func_t)(void);")
        table_candidate = table_candidate.replace(b"static const size_t g_recomp_table_size = 14092;",
            b"static const size_t g_recomp_table_size = sizeof(g_recomp_table) / sizeof(g_recomp_table[0]);")
        actor_files[chunk] = (chunk_original, chunk_candidate + entry)
        actor_files[dispatch] = (table_original, table_candidate)
    if args.trace_encounter_values:
        if not args.eregion_enc_template_entry:
            parser.error("--trace-encounter-values requires --eregion-enc-template-entry")
        chunk = root / "src/recomp/gen/recomp_0011.c"
        old_chunk, proposed = actor_files[chunk]
        probes = (
            (b"loc_001B7EC2: ;", br"""loc_001B7EC2: ;
    static _Thread_local unsigned template_reports;
    if (template_reports++ < 12)
        fprintf(stderr, "[ENCOUNTER] lookup=template active=%08X root=%08X result=%08X\n",
                MEM32(0x328FCC), MEM32(0x327F90), eax);"""),
            (b"loc_001B7F3D: ;", br"""loc_001B7F3D: ;
    static _Thread_local unsigned id_reports;
    if (id_reports++ < 12)
        fprintf(stderr, "[ENCOUNTER] lookup=active active=%08X root=%08X\n",
                MEM32(0x328FCC), MEM32(0x327F90));"""),
        )
        native_entry = proposed.index(b"void sub_001B7E70(void)")
        for before, after in probes:
            start = native_entry if before == b"loc_001B7EC2: ;" else 0
            prefix, tail = proposed[:start], proposed[start:]
            if tail.count(before) != 1:
                raise SystemExit("Unexpected encounter result anchor.")
            proposed = prefix + tail.replace(before, after)
        actor_files[chunk] = (old_chunk, b"#include <stdio.h>\n" + proposed)
    if args.trace_encounter_start:
        caller = root / "src/recomp/gen/recomp_0009.c"
        old_caller, proposed = actor_files.get(caller, (None, None))
        if old_caller is None:
            old_caller = proposed = caller.read_bytes()
        proposed = proposed.replace(b"\r\n", b"\n")
        anchors = (
            (b"loc_00137F60: ;", br"""loc_00137F60: ;
    const uint32_t start_return = MEM32(esp);
    const int script_start = start_return == 0x001B7E2Du;
    static _Thread_local unsigned reports;
    const int observe_start = script_start && reports < 8;
    if (observe_start) {
        ++reports;
        fprintf(stderr, "[ENCOUNTER-START] stage=entry arg=%08X active=%08X count=%08X context=%08X\n",
                MEM32(esp + 4), MEM32(0x328FCC), MEM32(0x327F78), MEM32(0x327F88));
    }"""),
            (b"loc_00137F8B: ;", br"""loc_00137F8B: ;
    if (observe_start)
        fprintf(stderr, "[ENCOUNTER-START] stage=gate result=%08X\n", eax);"""),
            (b"loc_00137F95: ;", br"""loc_00137F95: ;
    if (observe_start)
        fprintf(stderr, "[ENCOUNTER-START] stage=dispatch arg=%08X active=%08X manager=%08X\n",
                MEM32(esp + 4), MEM32(0x328FCC), MEM32(0x328F20));"""),
            (b"    { uint32_t _icall_target = MEM32(edx + 0x3C); PUSH32(esp, 0x00137FAAu);",
             br"""    if (observe_start)
        fprintf(stderr, "[ENCOUNTER-START] stage=call target=%08X arg=%08X\n",
                MEM32(edx + 0x3C), MEM32(esp + 4));
    { uint32_t _icall_target = MEM32(edx + 0x3C); PUSH32(esp, 0x00137FAAu);"""),
        )
        for before, after in anchors:
            if proposed.count(before) != 1:
                raise SystemExit("Unexpected script encounter start anchor.")
            proposed = proposed.replace(before, after)
        actor_files[caller] = (old_caller, b"#include <stdio.h>\n" + proposed)
    if args.diagnostic_input:
        path = root / "src/recomp_manual.c"
        original_input = path.read_bytes()
        actor_files[path] = (original_input, instrument_input(original_input))
    if args.trace_eregion_transfer:
        gen = root / "src/recomp/gen"
        site = gen / "recomp_0008.c"
        caller = gen / "recomp_0009.c"
        manual = root / "src/recomp_manual.c"
        patches = (
            (site, b"    g_seh_ebp = ebp; RECOMP_ITAIL(_jt); return; }",
             br"""    static _Thread_local unsigned reports;
    if (reports < 8) {
        ++reports;
        fprintf(stderr, "[EREGION-TABLE] record=%08X selector=%08X target=%08X "
                "table=%08X,%08X,%08X,%08X,%08X,%08X,%08X esp=%08X\n",
                eax, ecx, _jt, MEM32(0x1135B4), MEM32(0x1135B8), MEM32(0x1135BC),
                MEM32(0x1135C0), MEM32(0x1135C4), MEM32(0x1135C8), MEM32(0x1135CC), esp);
    }
    g_seh_ebp = ebp; RECOMP_ITAIL(_jt); return; }"""),
            (caller, b"    PUSH32(esp, 0x0012C18Bu); RECOMP_ABI_CALL(0x00113560u, sub_00113560); /* call 0x00113560 */",
             br"""    {
        uint32_t pre_esp = esp, pre_edi = edi, pre_esi = esi;
        PUSH32(esp, 0x0012C18Bu); RECOMP_ABI_CALL(0x00113560u, sub_00113560);
        static _Thread_local unsigned reports;
        if ((esp != pre_esp || edi != pre_edi || esi != pre_esi) && reports < 8) {
            ++reports;
            fprintf(stderr, "[EREGION-RECORD] esp=%08X/%08X edi=%08X/%08X esi=%08X/%08X\n",
                    pre_esp, esp, pre_edi, edi, pre_esi, esi);
        }
    }"""),
            (manual, b"void recomp_icall_fail_log(uint32_t va)\n{",
             br"""void recomp_icall_fail_log(uint32_t va)
{
    static _Thread_local unsigned eregion_reports;
    if (eregion_reports < 12 && (va == 0x001B7E70u || va == 0x00113500u || va == 0x000001B0u)) {
        ++eregion_reports;
        fprintf(stderr, "[EREGION-ICALL] target=%08X function=%08X esp=%08X "
                "stack=%08X,%08X,%08X eax=%08X ecx=%08X edx=%08X esi=%08X edi=%08X\n",
                va, g_current_guest_function, g_esp, MEM32(g_esp), MEM32(g_esp + 4),
                MEM32(g_esp + 8), g_eax, g_ecx, g_edx, g_esi, g_edi);
    }"""),
        )
        for path, old, new in patches:
            original_trace, proposed = actor_files[path] if path in actor_files else (path.read_bytes(), None)
            proposed = (proposed if proposed is not None else original_trace).replace(b"\r\n", b"\n")
            if path == site:
                begin = proposed.index(b"void sub_00113560(void)")
                end = proposed.index(b"\n}\n", begin)
                body = proposed[begin:end]
                if body.count(old) != 1:
                    raise SystemExit("Unexpected Eregion table transfer.")
                proposed = b"#include <stdio.h>\n" + proposed[:begin] + body.replace(old, new) + proposed[end:]
            else:
                if proposed.count(old) != 1:
                    raise SystemExit(f"Unexpected Eregion trace anchor in {path.name}.")
                proposed = proposed.replace(old, new)
                if path == caller:
                    proposed = b"#include <stdio.h>\n" + proposed
            actor_files[path] = (original_trace, proposed)
    if args.trace_combat_manager:
        if not args.trace_encounter_values:
            parser.error("--trace-combat-manager requires --trace-encounter-values")
        gen = root / "src/recomp/gen"
        manager_probe = br"""
static void ta_combat_manager_trace(uint32_t pc, uint32_t object)
{
    static _Thread_local unsigned reports;
    if (MEM32(0x328FCC) != 0x83Du || reports >= 16)
        return;
    ++reports;
    uint32_t table = object >= 0x10000u && object <= 0x03FFFFFCu ? MEM32(object) : 0;
    fprintf(stderr, "[COMBAT-MANAGER] site=%08X active=%08X manager=%08X vtable=%08X\n",
            pc, MEM32(0x328FCC), object, table);
}
"""
        for filename, sites in (
            ("recomp_0008.c", ((0x1228D5, b"esi"),)),
            ("recomp_0009.c", ((0x137CB9, b"0x32A1B8u"), (0x14FF46, b"ecx"))),
            ("recomp_0011.c", ((0x1DDEC0, b"ecx"), (0x1B7F3D, b"MEM32(0x328F20)"))),
            ("recomp_0012.c", (
                (0x1E7FD4, b"esi"), (0x205D25, b"esi"), (0x20880B, b"MEM32(0x32A230)"),
                (0x20B030, b"ecx"),
            )),
        ):
            path = gen / filename
            baseline, proposed = actor_files.get(path, (None, None))
            if baseline is None:
                baseline = proposed = path.read_bytes()
            proposed = proposed.replace(b"\r\n", b"\n")
            for pc, value in sites:
                anchor = f"loc_{pc:08X}: ;".encode()
                if proposed.count(anchor) != 1:
                    raise SystemExit("Unexpected combat manager trace anchor.")
                probe = f"\n    ta_combat_manager_trace(0x{pc:08X}u, ".encode() + value + b");"
                proposed = proposed.replace(anchor, anchor + probe)
            if filename == "recomp_0012.c":
                roster_sites = (0x20B0AB, 0x20B0B0, 0x20B0B5, 0x20B0BC)
                for pc in roster_sites:
                    anchor = f"loc_{pc:08X}: ;".encode()
                    if proposed.count(anchor) != 1:
                        raise SystemExit("Unexpected battle setup trace anchor.")
                    probe = br"""
    if (MEM32(0x328FCC) == 0x83Du)
        fprintf(stderr, "[COMBAT-SETUP] site=%08X active=%08X state=%08X,%08X,%08X,%08X\n",
                PC, MEM32(0x328FCC), MEM32(0x2824C8), MEM32(0x2824CC),
                MEM32(0x2824D0), MEM32(0x2824D4));
""".replace(b"PC", f"0x{pc:08X}u".encode())
                    proposed = proposed.replace(anchor, anchor + probe.rstrip(b"\n"))
                anchor = b"loc_0020B0AB: ;"
                roster = br"""
    if (MEM32(0x328FCC) == 0x83Du) {
        const uint32_t count = MEM32(0x2824D4);
        for (uint32_t slot = 0; slot < count && slot < 22; ++slot) {
            const uint32_t object = MEM32(0x2824D8 + slot * 4);
            if (object < 0x10000u || object > 0x03FFFF70u) continue;
            fprintf(stderr, "[COMBAT-CANDIDATE] slot=%u object=%08X id=%08X flags=%08X\n",
                    slot, object, MEM32(object + 0x70), MEM32(object + 0x88));
        }
    }
"""
                proposed = proposed.replace(anchor, anchor + roster.rstrip(b"\n"))
                for pc in roster_sites[1:]:
                    anchor = f"loc_{pc:08X}: ;".encode()
                    filtered = br"""
    if (MEM32(0x328FCC) == 0x83Du) {
        const uint32_t count = MEM32(0x282530);
        fprintf(stderr, "[COMBAT-FILTER] site=%08X count=%u group=%08X selected=%u result=%u\n",
                PC, count, MEM32(0x2824C8), MEM32(0x28258C), MEM32(0x2825E8));
        if (PC == 0x0020B0B0u) {
            for (uint32_t slot = 0; slot < count && slot < 22; ++slot) {
                const uint32_t object = MEM32(0x282534 + slot * 4);
                if (object < 0x10000u || object > 0x03FFFF70u) continue;
                fprintf(stderr, "[COMBAT-FILTER-OBJECT] slot=%u object=%08X generation=%08X flags=%08X\n",
                        slot, object, MEM32(object + 0x70), MEM32(object + 0x88));
            }
        }
    }
""".replace(b"PC", f"0x{pc:08X}u".encode())
                    proposed = proposed.replace(anchor, anchor + filtered.rstrip(b"\n"))
                transition_sites = {
                    0x20B27D: ("gate", "eax"),
                    0x20B298: ("publish", "esi"),
                    0x1FEF52: ("index", "eax"),
                    0x1FEF66: ("compare", "eax"),
                    0x1FEF82: ("actor", "eax"),
                }
                for pc, (phase, value) in transition_sites.items():
                    anchor = f"loc_{pc:08X}: ;".encode()
                    if proposed.count(anchor) != 1:
                        raise SystemExit(f"Unexpected battle transition probe anchor {pc:08X}.")
                    probe = f"""
    if (MEM32(0x328FCC) == 0x83Du)
        fprintf(stderr, "[COMBAT-TRANSITION] site={pc:08X} phase={phase} value=%08X "
                "manager=%08X comparison=%08X actor=%08X\\n",
                {value}, MEM32(0x328F20), MEM32(0x316AC8), MEM32(0x2824CC));
""".encode().rstrip(b"\n")
                    proposed = proposed.replace(anchor, anchor + probe)
            anchor = b"#include <math.h>"
            if proposed.count(anchor) != 1:
                raise SystemExit("Unexpected generated combat manager include anchor.")
            actor_files[path] = (baseline, proposed.replace(anchor, anchor + b"\n#include <stdio.h>\n" + manager_probe))
    if args.trace_combat_manager:
        for filename, sites in (
            ("recomp_0008.c", (0x121390, 0x1213A9, 0x12140E)),
            ("recomp_0012.c", (0x20B1D5, 0x1FEF71)),
        ):
            path = gen / filename
            baseline, proposed = actor_files.get(path, (None, None))
            if baseline is None:
                baseline = proposed = path.read_bytes()
            for pc in sites:
                marker = f"loc_{pc:08X}: ;".encode()
                if proposed.count(marker) != 1:
                    raise SystemExit(f"Unexpected actor table probe anchor {pc:08X}.")
                probe = br"""
    {
        static _Thread_local unsigned reports;
        if (MEM32(0x328FCC) == 0x83Du && (PREDICATE) && reports < 4) {
            ++reports;
            const uint32_t table = 0x316628u;
            const uint32_t vtable = MEM32(table);
            const uint32_t count = MEM32(table + 0x304u);
            fprintf(stderr, "[COMBAT-ACTOR-TABLE] site=%08X vtable=%08X count=%u selected=%08X\n",
                    PC, vtable, count, MEM32(table + 0x308u));
            for (uint32_t i = 0; i < count && i < 32; ++i) {
                const uint32_t slot = table + 0x10u + 24u * i;
                const uint32_t actor = MEM32(slot);
                const int valid = actor >= 0x10000u && actor <= 0x03FFFF70u;
                fprintf(stderr, "[COMBAT-ACTOR-SLOT] site=%08X slot=%u actor=%08X generation=%08X flags=%08X alive=%08X\n",
                        PC, i, actor, MEM32(slot + 4),
                        valid ? MEM32(actor + 0x88) : 0, valid ? MEM32(actor + 0x8C) : 0);
            }
        }
    }
""".replace(b"PREDICATE", b"esi == 0x316628u" if filename == "recomp_0008.c" else b"1")
                probe = probe.replace(b"PC", f"0x{pc:08X}u".encode())
                proposed = proposed.replace(marker, marker + probe.rstrip(b"\n"))
            actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed)
    if args.trace_combat_manager:
        path = gen / "recomp_0012.c"
        baseline, proposed = actor_files[path]
        probes = {
            b"loc_001EF575: ;": br"""
    if (ebp == 0x316628u && MEM32(0x328FCC) == 0x83Du)
        fprintf(stderr, "[COMBAT-ENUM-LIST] registry=%08X stride=%u registry_count=%u "
                "count=%u first=%08X last=%08X\n",
                MEM32(0x327F6C), MEM32(0x327F60), MEM32(0x327F64),
                MEM32(esp + 0x28u), MEM32(esp + 0x2Cu), MEM32(esp + 0x30u));
""",
            b"loc_001EF5B4: ;": br"""
    {
        static _Thread_local unsigned reports;
        if (ebp == 0x316628u && MEM32(0x328FCC) == 0x83Du && reports < 64) {
            ++reports;
            const uint32_t wrapper = eax;
            const int valid = wrapper >= 0x10000u && wrapper <= 0x03FFFF70u;
            const uint32_t actor = valid ? MEM32(wrapper + 0x88u) : 0;
            const int actor_valid = actor >= 0x10000u && actor <= 0x03FFFF8Cu;
            fprintf(stderr, "[COMBAT-ENUM-REFERENCE] index=%08X wrapper=%08X actor=%08X "
                    "stamp=%08X generation=%08X\n",
                    edx, wrapper, actor, valid ? MEM32(wrapper + 0x8Cu) : 0,
                    actor_valid ? MEM32(actor + 0x70u) : 0);
        }
    }
""",
            b"loc_001EF5E1: ;": br"""
    {
        static _Thread_local unsigned reports;
        if (ebp == 0x316628u && MEM32(0x328FCC) == 0x83Du && reports < 64) {
            ++reports;
            const uint32_t type = MEM16(edi + 0x78u);
            fprintf(stderr, "[COMBAT-ACTOR-ENUM] object=%08X generation=%08X type=%04X "
                    "flags=%08X type_flags=%08X ordinal=%u\n",
                    edi, MEM32(edi + 0x70u), type, MEM32(edi + 0x88u),
                    type == 0xDu ? MEM32(edi + 0xE14u) : 0, MEM32(ebp + 0x304u));
        }
    }
""",
            b"loc_001E7597: ;": br"""
    if (ebx == 0x316638u && MEM32(0x328FCC) == 0x83Du)
        fprintf(stderr, "[COMBAT-ACTOR-WRITER] caller=%08X previous=%08X "
                "actor=%08X generation=%08X\n",
                MEM32(esp + 4), MEM32(ebx), edi, MEM32(edi + 0x70u));
""",
        }
        for marker, probe in probes.items():
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected actor writer probe anchor {marker!r}.")
            proposed = proposed.replace(marker, marker + probe.rstrip(b"\n"))
        actor_files[path] = (baseline, proposed)
    if args.trace_combat_manager:
        path = gen / "recomp_0006.c"
        baseline, proposed = actor_files.get(path, (None, None))
        if baseline is None:
            baseline = proposed = path.read_bytes()
        registry_entry = br"""
    static _Thread_local unsigned registry_reports;
    const int trace_registry = MEM32(0x328FCC) == 0x83Du
        && MEM32(esp) == 0x135E5Cu && MEM32(esp + 0x6Cu) == 0x1EF575u
        && MEM32(ebx) == 0x24D574u && registry_reports < 256;
    const uint32_t registry_wrapper = trace_registry ? MEM32(esp + 4) : 0;
    const int registry_valid = registry_wrapper >= 0x10000u && registry_wrapper <= 0x03FFFF70u;
    const uint32_t registry_actor = registry_valid ? MEM32(registry_wrapper + 0x88u) : 0;
    const uint32_t registry_stamp = registry_valid ? MEM32(registry_wrapper + 0x8Cu) : 0;
    const int registry_actor_valid = registry_actor >= 0x10000u && registry_actor <= 0x03FFFF70u;
    const uint32_t registry_generation = registry_actor_valid ? MEM32(registry_actor + 0x70u) : 0;
    const uint32_t registry_health = registry_actor_valid ? MEM32(registry_actor + 0x8Cu) : 0;
"""
        registry_result = br"""
    if (trace_registry && registry_valid) {
        ++registry_reports;
        fprintf(stderr, "[COMBAT-REGISTRY-PREDICATE] wrapper=%08X actor=%08X "
                "stamp=%08X generation=%08X health=%08X accepted=%u\n",
                registry_wrapper, registry_actor, registry_stamp,
                registry_generation, registry_health, (unsigned)LO8(eax));
    }
"""
        for marker, probe in (
            (b"loc_000EC8A0: ;", registry_entry),
            (b"loc_000EC8AF: ;", registry_result),
        ):
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected actor registry probe anchor {marker!r}.")
            proposed = proposed.replace(marker, marker + probe.rstrip(b"\n"))
        actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed)
    if args.trace_combat_manager:
        for filename, marker, probe in (
            ("recomp_0011.c", b"loc_001C273D: ;", br"""
    if (esi != 0 && esi == MEM32(0x327F6C) && MEM32(0x328FCC) == 0x83Du) {
        const int valid = eax >= 0x10000u && eax <= 0x03FFFF8Cu;
        fprintf(stderr, "[COMBAT-BIND-LOOKUP] wrapper=%08X resource=%08X "
                "index=%08X actor=%08X generation=%08X\n",
                esi, MEM32(esi + 0x50u), MEM32(esi + 0x70u), eax,
                valid ? MEM32(eax + 0x70u) : 0);
    }
"""),
            ("recomp_0009.c", b"loc_00136EBF: ;", br"""
    if (ebp != 0 && ebp == MEM32(0x327F6C) && MEM32(0x328FCC) == 0x83Du) {
        const int valid = edi >= 0x10000u && edi <= 0x03FFFF8Cu;
        fprintf(stderr, "[COMBAT-BIND-WRITE] caller=%08X wrapper=%08X "
                "previous=%08X actor=%08X generation=%08X\n",
                MEM32(esp + 0xCu), ebp, MEM32(eax), edi,
                valid ? MEM32(edi + 0x70u) : 0);
    }
"""),
        ):
            path = gen / filename
            baseline, proposed = actor_files[path]
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected actor binding probe anchor {marker!r}.")
            actor_files[path] = (baseline, proposed.replace(marker, marker + probe.rstrip(b"\n")))
    if args.trace_combat_manager:
        path = gen / "recomp_0011.c"
        baseline, proposed = actor_files[path]
        party_probes = (
            (b"loc_0019A780: ;", br"""
    {
        static _Thread_local unsigned reports;
        const uint32_t party = MEM32(esp + 4u);
        if (party == 0x3197D0u && reports < 24) {
            ++reports;
            const uint32_t slots = MEM32(party + 4u);
            fprintf(stderr, "[COMBAT-PARTY-ORDER] caller=%08X encounter=%08X slots=%u "
                    "enabled=%u selected=%08X\n", MEM32(esp), MEM32(0x328FCC),
                    slots, MEM32(party + 8u), MEM32(party + 0x10u));
            for (uint32_t i = 0; i < slots && i < 6; ++i) {
                const uint32_t entry = party + 0xB9Cu + 32u * i;
                const uint32_t actor = MEM32(entry + 8u);
                const int valid = actor >= 0x10000u && actor <= 0x03FFFF8Cu;
                fprintf(stderr, "[COMBAT-PARTY-SLOT] slot=%u actor=%08X generation=%08X flags=%02X\n",
                        i, actor, valid ? MEM32(actor + 0x70u) : 0, MEM8(entry + 5u));
            }
        }
    }
"""),
            (b"loc_0019A834: ;", br"""
    if (ebp == 0x3197D0u)
        fprintf(stderr, "[COMBAT-PARTY-SWAP] encounter=%08X destination=%08X source_index=%u\n",
                MEM32(0x328FCC), ebx + 4u, esi);
"""),
        )
        for marker, probe in party_probes:
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected party order probe anchor {marker!r}.")
            proposed = proposed.replace(marker, marker + probe.rstrip(b"\n"))
        actor_files[path] = (baseline, proposed)
    if args.trace_combat_manager:
        path = gen / "recomp_0012.c"
        baseline, proposed = actor_files[path]
        toggle_probes = (
            (b"loc_002030C0: ;", br"""
    if (MEM32(esp + 4u) == 0x3197D0u) {
        const uint32_t name = MEM32(esp + 8u);
        const int valid = name >= 0x10000u && name <= 0x03FFFFFCu;
        fprintf(stderr, "[COMBAT-PARTY-TOGGLE] caller=%08X encounter=%08X "
                "name=%08X name_prefix=%08X enable=%u enabled=%u\n",
                MEM32(esp), MEM32(0x328FCC), name, valid ? MEM32(name) : 0,
                MEM8(esp + 0xCu), MEM32(0x3197D8u));
    }
"""),
            (b"loc_002030ED: ;", br"""
    if (ebp == 0x3197D0u)
        fprintf(stderr, "[COMBAT-PARTY-NAME-RESULT] index=%08X\n", eax);
"""),
            (b"loc_0020313F: ;", br"""
    if (ebp == 0x3197D0u)
        fprintf(stderr, "[COMBAT-PARTY-FLAG-WRITE] slot=%08X flags_before=%02X flags_after=%02X\n",
                esi, MEM8(esi + 5u), (unsigned)LO8(eax));
"""),
        )
        for marker, probe in toggle_probes:
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected party toggle probe anchor {marker!r}.")
            proposed = proposed.replace(marker, marker + probe.rstrip(b"\n"))
        actor_files[path] = (baseline, proposed)
    if args.trace_combat_manager:
        for filename, marker, probe in (
            ("recomp_0009.c", b"loc_0013FF00: ;", br"""
    {
        static _Thread_local unsigned writes;
        const uint32_t key = MEM32(esp + 4u);
        if (writes < 32 && key >= 0x10000u && key <= 0x03FFFFCCu &&
            MEM32(key + 0x14u) == 0x76644167u &&
            MEM32(key + 0x18u) == 0x75746E65u &&
            MEM32(key + 0x1Cu) == 0x61436572u &&
            MEM32(key + 0x20u) == 0x61626C6Cu &&
            esi >= 0x10000u && esi <= 0x03FFFFB8u) {
            const uint32_t top = MEM32(esi);
            if (top >= 0x10008u && top <= 0x04000000u) {
                ++writes;
                const uint32_t caller = MEM32(esp);
                fprintf(stderr, "[SCRIPT-ADVENTURE-WRITE] caller=%08X context=%08X table=%08X key=%08X value=%08X/%08X name=%.32s",
                        caller, esi, MEM32(esi + 0x44u), key, MEM32(top - 8u), MEM32(top - 4u),
                        (const char *)XBOX_PTR(key + 0x14u));
                if (caller == 0x00174F7Cu) {
                    const uint32_t next = MEM32(esp + 0x18u);
                    const uint32_t proto = MEM32(esp + 0x24u);
                    if (proto >= 0x10000u && proto <= 0x03FFFFE4u) {
                        const uint32_t start = MEM32(proto + 0x18u);
                        if (start >= 0x10000u && start <= 0x03FFFFF0u &&
                            next >= start + 4u && next <= 0x04000000u &&
                            ((next - start) & 3u) == 0) {
                            fprintf(stderr, " pc=%X op=%08X code_prefix=%08X,%08X,%08X,%08X",
                                    (next - start) / 4u - 1u, MEM32(next - 4u),
                                    MEM32(start), MEM32(start + 4u), MEM32(start + 8u), MEM32(start + 12u));
                        }
                    }
                }
                fputc('\n', stderr);
            }
        }
    }
"""),
            ("recomp_0010.c", b"loc_00174C80: ;", br"""
    uint32_t ta_party_code = 0;
    {
        static _Thread_local unsigned reports;
        const uint32_t closure = MEM32(esp + 8u);
        if (reports < 96 && closure >= 0x10000u && closure <= 0x03FFFFFCu) {
            const uint32_t proto = MEM32(closure);
            if (proto >= 0x10000u && proto <= 0x03FFFFE4u) {
                const uint32_t code = MEM32(proto + 0x18u);
                if (code >= 0x10000u && code <= 0x03FFFFF0u) {
                    const uint32_t w0 = MEM32(code), w1 = MEM32(code + 4u);
                    const uint32_t w2 = MEM32(code + 8u), w3 = MEM32(code + 12u);
                    const int party = w0 == 0xCu && w1 == 0xBu && w2 == 0x8002D4C6u && w3 == 0x7FFFFFC6u;
                    const int other = w0 == 0x4Bu && w1 == 0x800002E7u && w2 == 0x4Bu && w3 == 0x7FFFFFC6u;
                    const int entrance = w0 == 0xCu && w1 == 0xBu && w2 == 0x8001DAC6u && w3 == 0x7FFFFFC6u;
                    const int party_parent = w0 == 0xCu && w1 == 0x80000227u && w2 == 0x4Cu && w3 == 0xCu;
                    if (party_parent) ta_party_code = code;
                    const int party_install = w0 == 0x4Bu && w1 == 0xEu && w2 == 0x7FFFFFC6u && w3 == 0x80000123u;
                    const int install_owner = w0 == 0xCu && w1 == 0x44u && w2 == 0x7FFFFFC6u && w3 == 0x800111C6u;
                    const int consume_owner = w0 == 0xBu && w1 == 0xEu && w2 == 0x7FFFFFC6u && w3 == 0x800002E0u;
                    if (party || other || entrance || party_parent || party_install || install_owner || consume_owner) {
                        ++reports;
                        const uint32_t caller = MEM32(esp);
                        const uint32_t parent = caller == 0x00175920u ? MEM32(esp + 0x34u) : 0;
                        fprintf(stderr, "[SCRIPT-ENTRY] prefix=%08X,%08X,%08X,%08X caller=%08X parent=%08X",
                                w0, w1, w2, w3, caller, parent);
                        if (parent == 0x0017ADD5u && MEM32(esp + 0x44u) == 0x000FAF8Bu) {
                            const uint32_t origin = MEM32(esp + 0xB0u);
                            fprintf(stderr, " protected_caller=%08X", origin);
                        }
                        if (parent == 0x00174D73u || parent == 0x00175687u) {
                            const uint32_t outer = MEM32(esp + 0x60u);
                            const uint32_t next = MEM32(esp + 0x54u);
                            if (outer >= 0x10000u && outer <= 0x03FFFFE4u) {
                                const uint32_t start = MEM32(outer + 0x18u);
                                if (start >= 0x10000u && start <= 0x03FFFFF0u &&
                                    next >= start + 4u && next <= 0x04000000u &&
                                    ((next - start) & 3u) == 0) {
                                    fprintf(stderr, " outer=%08X,%08X,%08X,%08X pc=%X op=%08X",
                                            MEM32(start), MEM32(start + 4u), MEM32(start + 8u), MEM32(start + 12u),
                                            (next - start) / 4u - 1u, MEM32(next - 4u));
                                }
                            }
                        }
                        fputc('\n', stderr);
                    }
                }
            }
        }
    }
"""),
            ("recomp_0010.c", b"loc_00174D10: ;", br"""
    if (ta_party_code) {
        static _Thread_local unsigned parent_steps;
        const uint32_t pc = MEM32(esp + 0x10u);
        if (parent_steps < 128 && pc >= ta_party_code && pc <= 0x03FFFFFCu &&
            ((pc - ta_party_code) & 3u) == 0) {
            ++parent_steps;
            fprintf(stderr, "[SCRIPT-PARTY-PARENT] pc=%X op=%08X",
                    (pc - ta_party_code) / 4u, MEM32(pc));
            if (pc == ta_party_code + 4u && MEM32(pc) == 0x80000227u &&
                ebp >= 0x10008u && ebp <= 0x04000000u) {
                fprintf(stderr, " tested=%08X/%08X context=%08X table=%08X",
                        MEM32(ebp - 8u), MEM32(ebp - 4u), edi, MEM32(edi + 0x44u));
                const uint32_t constants = MEM32(esp + 0x14u);
                if (constants >= 0x10000u && constants <= 0x03FFFFFCu) {
                    const uint32_t key = MEM32(constants);
                    if (key >= 0x10000u && key <= 0x03FFFFD0u) {
                        fprintf(stderr, " key=%08X text=%08X,%08X,%08X,%08X", key,
                                MEM32(key + 0x14u), MEM32(key + 0x18u),
                                MEM32(key + 0x1Cu), MEM32(key + 0x20u));
                    }
                }
            }
            fputc('\n', stderr);
        }
    }
"""),
            ("recomp_0010.c", b"    PUSH32(esp, 0x00185D52u); RECOMP_ABI_CALL(0x000FAF40u,", br"""
    {
        static _Thread_local unsigned handler_reports;
        if (handler_reports < 96) {
            const uint32_t id = MEM32(ebp);
            const uint32_t tag = MEM32(edi);
            const uint32_t closure = MEM32(edi + 4u);
            uint32_t code = 0;
            if (tag == 5 && closure >= 0x10000u && closure <= 0x03FFFFFCu) {
                const uint32_t proto = MEM32(closure);
                if (proto >= 0x10000u && proto <= 0x03FFFFE4u) {
                    code = MEM32(proto + 0x18u);
                    if (code < 0x10000u || code > 0x03FFFFF0u)
                        code = 0;
                }
            }
            if (id == 0x7D0u || (code && MEM32(code) == 0xBu &&
                MEM32(code + 4u) == 0xEu && MEM32(code + 8u) == 0x7FFFFFC6u &&
                MEM32(code + 12u) == 0x800002E0u)) {
                ++handler_reports;
                fprintf(stderr, "[SCRIPT-MESSAGE-HANDLER] event=%08X/%08X/%08X record=%08X handler_tag=%08X",
                        id, MEM32(ebp + 4u), MEM32(ebp + 8u), ebp, tag);
                if (code)
                    fprintf(stderr, " code_prefix=%08X,%08X,%08X,%08X",
                            MEM32(code), MEM32(code + 4u), MEM32(code + 8u), MEM32(code + 12u));
                fputc('\n', stderr);
            }
        }
    }
"""),
            ("recomp_0011.c", b"loc_00198707: ;", br"""
    static _Thread_local unsigned vblank_wait_reports;
    const int ta_trace_vblank_wait = vblank_wait_reports < 16;
    const uint32_t ta_wait_object = MEM32(0x238938u) + 0x1DBCu;
    const uint32_t ta_wait_before = ta_trace_vblank_wait ? MEM32(0x30AF68u) : 0;
    const uint32_t ta_wait_signal = ta_trace_vblank_wait ? MEM32(ta_wait_object + 4u) : 0;
    const uint32_t ta_d3d_before = ta_trace_vblank_wait ? MEM32(ta_wait_object + 0x2Cu) : 0;
"""),
            ("recomp_0011.c", b"loc_0019872A: ;", br"""
    if (ta_trace_vblank_wait) {
        ++vblank_wait_reports;
        fprintf(stderr, "[SCRIPT-ADVENTURE-WAIT] object=%08X signal_before=%08X status=%08X vblank_before=%08X vblank_after=%08X previous=%08X d3d_before=%08X d3d_after=%08X type=%02X\n",
                ta_wait_object, ta_wait_signal, eax, ta_wait_before, MEM32(0x30AF68u), MEM32(0x2FD284u),
                ta_d3d_before, MEM32(ta_wait_object + 0x2Cu), (unsigned)MEM8(ta_wait_object));
    }
"""),
            ("recomp_0008.c", b"loc_0011F640: ;", br"""
    static _Thread_local unsigned clock_reports[3];
    const unsigned clock_slot = MEM32(esp) == 0x001C0ACAu ? 0u :
                                MEM32(esp) == 0x002022A6u ? 1u : 2u;
    const int ta_trace_clock = clock_reports[clock_slot] < 48 && MEM32(0x2FEC68u) <= 6u;
    uint32_t ta_current_vblank = 0, ta_reset_clock = 0;
"""),
            ("recomp_0008.c", b"    MEM32(0x2FD284) = eax;", br"""
    if (ta_trace_clock) {
        ta_current_vblank = eax;
        ta_reset_clock = LO8(ecx);
    }
"""),
            ("recomp_0008.c", b"loc_0011F6A1: ;", br"""
    if (ta_trace_clock) {
        ++clock_reports[clock_slot];
        fprintf(stderr, "[SCRIPT-ADVENTURE-CLOCK] caller=%08X tick=%08X sample=%08X prior=%08X reset=%02X delta=%.9g\n",
                MEM32(esp + 4u), MEM32(0x2FEC68u), ta_current_vblank, edx, ta_reset_clock, (double)xmm0.f[0]);
    }
"""),
            ("recomp_0011.c", b"loc_0019B170: ;", br"""
    {
        static _Thread_local unsigned reports;
        if (reports < 32) {
            ++reports;
            fprintf(stderr, "[SCRIPT-ADVENTURE-CONSUMER-SOURCE] caller=%08X object=%08X tick=%08X\n",
                    MEM32(esp), MEM32(esp + 4u), MEM32(0x2FEC68u));
        }
    }
"""),
            ("recomp_0010.c", b"loc_00189C3D: ;", br"""
    if (MEM32(esi + 0x14u) == 0x12Fu) {
        static _Thread_local unsigned reports;
        if (reports < 64) {
            ++reports;
            fprintf(stderr, "[SCRIPT-ADVENTURE-TIMER] tick=%08X entry=%08X state=%08X reload=%08X remaining=%08X delta=%08X selector=%08X primary=%08X\n",
                    MEM32(0x2FEC68u), esi, MEM32(esi), MEM32(esi + 4u), MEM32(esi + 0xCu),
                    MEM32(esp + 0xCu), MEM32(0x26B0A4u), MEM32(esi + 0x10u));
        }
    }
"""),
            ("recomp_0010.c", b"loc_00189C67: ;", br"""
    if (MEM32(esi + 0x14u) == 0x12Fu)
        fprintf(stderr, "[SCRIPT-ADVENTURE-TIMER-GATE] tick=%08X result=%02X selector=%08X\n",
                MEM32(0x2FEC68u), (unsigned)LO8(eax), MEM32(0x26B0A4u));
"""),
            ("recomp_0010.c", b"loc_00189C8D: ;", br"""
    if (MEM32(esi + 0x14u) == 0x12Fu)
        fprintf(stderr, "[SCRIPT-ADVENTURE-TIMER-RETURN] tick=%08X result=%.9g threshold=%.9g\n",
                MEM32(0x2FEC68u), (double)xmm0.f[0], (double)MEMF(0x259294u));
"""),
            ("recomp_0010.c", b"loc_00185450: ;", br"""
    const uint32_t ta_run_script_caller = MEM32(esp);
    const uint32_t ta_run_script_request = MEM32(esp + 4u);
"""),
            ("recomp_0010.c", b"    PUSH32(esp, 0x001856F1u); RECOMP_ABI_CALL(0x000FAF40u,", br"""
    if (MEM32(esi) == 5) {
        const uint32_t closure = MEM32(esi + 4u);
        if (closure >= 0x10000u && closure <= 0x03FFFFFCu) {
            const uint32_t proto = MEM32(closure);
            if (proto >= 0x10000u && proto <= 0x03FFFFE4u) {
                const uint32_t code = MEM32(proto + 0x18u);
                if (code >= 0x10000u && code <= 0x03FFFFF0u &&
                    MEM32(code) == 0xCu && MEM32(code + 4u) == 0x44u &&
                    MEM32(code + 8u) == 0x7FFFFFC6u && MEM32(code + 12u) == 0x800111C6u) {
                    fprintf(stderr, "[SCRIPT-ADVENTURE-INSTALL-SOURCE] caller=%08X request=%08X closure=%08X tick=%08X\n",
                            ta_run_script_caller, ta_run_script_request, closure, MEM32(0x2FEC68u));
                }
            }
        }
    }
"""),
            ("recomp_0010.c", b"loc_001899E0: ;", br"""
    {
        static _Thread_local unsigned producers;
        if (producers < 64 && esi == 0xAF0u && eax == 1u && ecx == 0) {
            ++producers;
            fprintf(stderr, "[SCRIPT-MESSAGE-2800-PRODUCER] caller=%08X args=%08X,%08X,%08X,%08X\n",
                    MEM32(esp), MEM32(esp + 4u), MEM32(esp + 8u), MEM32(esp + 0xCu), MEM32(esp + 0x10u));
        }
    }
"""),
            ("recomp_0010.c", b"loc_001857F0: ;", br"""
    {
        static _Thread_local unsigned event_reports;
        const uint32_t record = MEM32(esp + 4u);
        if (event_reports < 64 && record &&
            (MEM32(record) == 0x7D0u ||
             (MEM32(record) == 0xAF0u && MEM32(record + 4u) == 1u && MEM32(record + 8u) == 0))) {
            ++event_reports;
            fprintf(stderr, "[SCRIPT-MESSAGE-SUBMIT] caller=%08X record=%08X words=%08X,%08X,%08X,%08X,%08X,%08X\n",
                    MEM32(esp), record, MEM32(record), MEM32(record + 4u), MEM32(record + 8u),
                    MEM32(record + 0xCu), MEM32(record + 0x10u), MEM32(record + 0x14u));
        }
    }
"""),
            ("recomp_0010.c", b"loc_0018CFE0: ;", br"""
    {
        static _Thread_local unsigned reports;
        const uint32_t context = MEM32(esp + 4u);
        if (context >= 0x10000u && context <= 0x03FFFFECu) {
            const uint32_t first = MEM32(context + 0x10u);
            const uint32_t end = MEM32(context);
            if (first >= 0x10000u && first <= end && end <= 0x03FFFFFCu
                && end - first <= 40u && ((end - first) & 7u) == 0) {
                const uint32_t count = (end - first) / 8u;
                const int party_id = count >= 2 && MEM32(first + 0xCu) == 0x45354000u;
                if (reports < 256 || party_id) {
                    ++reports;
                    fprintf(stderr, "[SCRIPT-SENDMSG] caller=%08X context=%08X count=%u",
                            MEM32(esp), context, count);
                    if (MEM32(esp) == 0x000DE61Cu &&
                        MEM32(esp + 0x10u) == 0x00175913u &&
                        (MEM32(esp + 0x38u) == 0x00174D73u ||
                         MEM32(esp + 0x38u) == 0x00175687u)) {
                        const uint32_t next = MEM32(esp + 0x58u);
                        const uint32_t proto = MEM32(esp + 0x64u);
                        if (proto >= 0x10000u && proto <= 0x03FFFFE4u) {
                            const uint32_t start = MEM32(proto + 0x18u);
                            if (start >= 0x10000u && start <= 0x03FFFFF0u &&
                                next >= start + 4u && next <= 0x04000000u &&
                                ((next - start) & 3u) == 0) {
                                fprintf(stderr, " vm_return=%08X proto=%08X pc=%X op=%08X",
                                        MEM32(esp + 0x38u), proto,
                                        (next - start) / 4u - 1u, MEM32(next - 4u));
                                fprintf(stderr, " code_prefix=%08X,%08X,%08X,%08X",
                                        MEM32(start), MEM32(start + 4u),
                                        MEM32(start + 8u), MEM32(start + 12u));
                            }
                        }
                    }
                    for (uint32_t i = 0; i < count; ++i)
                        fprintf(stderr, " %08X/%08X", MEM32(first + i * 8u), MEM32(first + i * 8u + 4u));
                    fprintf(stderr, "\n");
                }
            }
        }
    }
"""),
            ("recomp_0010.c", b"loc_0018D370: ;", br"""
    if (MEM32(esp + 0x14u) == 0xB54u)
        fprintf(stderr, "[SCRIPT-PARTY-PREPARE] context=%08X subtype=%08X arg=%08X\n",
                ebx, ebp, MEM32(esp + 0x20u));
"""),
            ("recomp_0010.c", b"loc_001899E0: ;", br"""
    if (esi == 0xB54u)
        fprintf(stderr, "[COMBAT-PARTY-SUBMIT] caller=%08X subtype=%08X type=%08X arg=%08X\n",
                MEM32(esp), eax, ecx, MEM32(esp + 4u));
"""),
            ("recomp_0010.c", b"loc_00189A6F: ;", br"""
    if (MEM32(esp) == 0xB54u)
        fprintf(stderr, "[COMBAT-PARTY-DISPATCH] subtype=%08X type=%08X target=%08X\n",
                MEM32(esp + 4u), MEM32(esp + 8u), eax);
"""),
            ("recomp_0012.c", b"loc_002060F0: ;", br"""
    {
        const uint32_t record = MEM32(esp + 4u);
        if (record >= 0x10000u && record <= 0x03FFFFF0u && MEM32(record) == 0xB54u)
            fprintf(stderr, "[COMBAT-PARTY-EVENT] caller=%08X subtype=%08X type=%08X arg=%08X\n",
                    MEM32(esp), MEM32(record + 4u), MEM32(record + 8u), MEM32(record + 0xCu));
    }
"""),
        ):
            path = gen / filename
            baseline, proposed = actor_files.get(path, (None, None))
            if baseline is None:
                baseline = proposed = path.read_bytes()
            if proposed.count(marker) != 1:
                raise SystemExit(f"Unexpected party event probe anchor {marker!r}.")
            replacement = marker + probe.rstrip(b"\n")
            if marker.startswith(b"    "):
                replacement = probe.lstrip(b"\n")+ marker
            actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed.replace(marker, replacement))
    if args.trace_combat_wipe:
        path = root / "src/recomp/gen/recomp_0012.c"
        baseline, proposed = actor_files.get(path, (None, None))
        if baseline is None:
            baseline = proposed = path.read_bytes()
        proposed = proposed.replace(b"\r\n", b"\n")
        anchor = b"#include <math.h>"
        if proposed.count(anchor) != 1:
            raise SystemExit("Unexpected wipe diagnostic include anchor.")
        state = br"""
#include <stdio.h>
#include <string.h>
static void ta_combat_wipe_trace(unsigned index, uint32_t pc, uint32_t self,
                                uint32_t regs_arg, uint32_t result)
{
    static _Thread_local uint32_t previous[3][4];
    static _Thread_local unsigned seen[3], reports;
    if (self != 0x32A1B8u || MEM32(0x328FCC) != 0x83Du || reports >= 20)
        return;
    const uint32_t context = MEM32(0x327F88);
    const uint32_t fields[4] = {
        MEM32(self + 4), MEM32(self + 8) & 0xFFFFFFu,
        MEM32(0x3280D4), index == 0 ? result & 255u : result
    };
    if (seen[index] && !memcmp(previous[index], fields, sizeof(fields)))
        return;
    ++reports;
    seen[index] = 1;
    memcpy(previous[index], fields, sizeof(fields));
    fprintf(stderr, "[COMBAT-WIPE] site=%08X state=%08X,%08X result=%08X "
            "context=%08X count=%08X pending=%08X elapsed=%08X\n",
            pc, fields[0], fields[1], result, context, MEM32(0x327F78),
            fields[2], regs_arg == 0x328F20u ? MEM32(regs_arg + 0x290) : 0);
}
"""
        proposed = proposed.replace(anchor, anchor + b"\n" + state)
        for index, (pc, result) in enumerate(((0x1E7E06, b"eax"), (0x1E7E92, b"0"), (0x1E7FAF, b"0"))):
            anchor = f"loc_{pc:08X}: ;".encode()
            if proposed.count(anchor) != 1:
                raise SystemExit("Unexpected combat wipe gate anchor.")
            probe = f"\n    ta_combat_wipe_trace({index}, 0x{pc:08X}u, esi, edi, ".encode()
            proposed = proposed.replace(anchor, anchor + probe + result + b");")
        actor_files[path] = (baseline, proposed)
    if args.trace_combat_wipe_event:
        gen = root / "src/recomp/gen"
        for filename, pc, record in (
            ("recomp_0006.c", 0xE8520, b"edi"),
            ("recomp_0009.c", 0x137F10, b"MEM32(esp + 4)"),
            ("recomp_0008.c", 0x10BBD0, b"eax"),
        ):
            path = gen / filename
            baseline, proposed = actor_files.get(path, (None, None))
            if baseline is None:
                baseline = proposed = path.read_bytes()
            proposed = proposed.replace(b"\r\n", b"\n")
            anchor = f"loc_{pc:08X}: ;".encode()
            if proposed.count(anchor) != 1:
                raise SystemExit("Unexpected combat wipe event trace anchor.")
            probe = br"""
    {
        static _Thread_local unsigned events;
        const uint32_t record = RECORD;
        if (events < 24 && MEM32(0x328FCC) == 0x83Du && record >= 0x10000u &&
            record <= 0x03FFFFF4u && MEM32(record + 8) == 11u && FIRST) {
            ++events;
            fprintf(stderr, "[WIPE-EVENT] site=%08X record=%08X subtype=%08X return=%08X\n",
                    SITE, record, MEM32(record + 4), RETURN);
        }
    }
"""
            original_return = b"MEM32(esp + 8)" if pc == 0xE8520 else b"MEM32(esp)"
            probe = probe.replace(b"RECORD", record).replace(b"SITE", f"0x{pc:08X}u".encode())
            probe = probe.replace(b"RETURN", original_return).replace(b"FIRST", b"esi == 0" if pc == 0xE8520 else b"1")
            actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed.replace(anchor, anchor + probe.rstrip(b"\n")))
        path = gen / "recomp_0011.c"
        baseline, proposed = actor_files.get(path, (None, None))
        if baseline is None:
            baseline = proposed = path.read_bytes()
        proposed = proposed.replace(b"\r\n", b"\n")
        probes = (
            (b"loc_001A0480: ;", br"""loc_001A0480: ;
    static _Thread_local unsigned wipe_producer_reports;
    const int report_wipe_producer = MEM32(0x328FCC) == 0x83Du && wipe_producer_reports < 16;"""),
            (b"    edi = MEM32(esp + 0x18);\n    _fa = (uint32_t)(MEM8(edi + 0x84))",
             br"""    edi = MEM32(esp + 0x18);
    if (report_wipe_producer) {
        ++wipe_producer_reports;
        fprintf(stderr, "[WIPE-PRODUCER] object=%08X flags=%08X payload=%08X return=%08X\n",
                edi, MEM32(edi + 0x84), MEM32(edi + 0xA0), MEM32(esp + 0x14));
    }
    _fa = (uint32_t)(MEM8(edi + 0x84))"""),
            (b"    PUSH32(esp, 0x001A04D0u); RECOMP_ABI_CALL(0x001899E0u, sub_001899E0);",
             br"""    if (report_wipe_producer)
        fprintf(stderr, "[WIPE-PRODUCER] submit=%08X subtype=%08X type=%08X\n", esi, eax, ecx);
    PUSH32(esp, 0x001A04D0u); RECOMP_ABI_CALL(0x001899E0u, sub_001899E0);"""),
        )
        for anchor, probe in probes:
            if proposed.count(anchor) != 1:
                raise SystemExit("Unexpected combat wipe producer trace anchor.")
            proposed = proposed.replace(anchor, probe)
        actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed)
        path = gen / "recomp_0000.c"
        baseline, proposed = actor_files.get(path, (None, None))
        if baseline is None:
            baseline = proposed = path.read_bytes()
        proposed = proposed.replace(b"\r\n", b"\n")
        anchor = b"loc_00014A40: ;"
        if proposed.count(anchor) != 1:
            raise SystemExit("Unexpected Trigger dispatch trace anchor.")
        probe = br"""loc_00014A40: ;
    static _Thread_local unsigned trigger_reports;
    const int trace_trigger = eax == 17u && MEM32(0x328FCC) == 0x83Du && trigger_reports < 24;
    if (trace_trigger) {
        ++trigger_reports;
        uint32_t payload = MEM32(edi + 0xA0);
        fprintf(stderr, "[WIPE-TRIGGER] caller=%08X object=%08X flags=%08X "
                "time=%08X payload=%08X subtype=%08X target=%08X\n",
                MEM32(esp), edi, MEM32(edi + 0x84), MEM32(esp + 4), payload,
                payload >= 0x10000u && payload <= 0x03FFFFFCu ? MEM32(payload) : 0xFFFFFFFFu,
                MEM32(0x277734));
    }"""
        actor_files[path] = (baseline, b"#include <stdio.h>\n" + proposed.replace(anchor, probe))
    if args.capture_presented_frames:
        path = root / "vendor/xboxrecomp/src/video/fb_present.c"
        original_present = path.read_bytes()
        proposed = original_present.replace(b"\r\n", b"\n")
        anchor = b"    while (InterlockedCompareExchange(&s_fb_running, 1, 1)) {\n"
        if proposed.count(anchor) != 1:
            raise SystemExit("Unexpected framebuffer capture loop.")
        proposed = proposed.replace(anchor, br"""    const char *series = getenv("THIRDAGE_PRESENT_DUMP");
    ULONGLONG next_capture = GetTickCount64();
    unsigned captures = 0;
    while (InterlockedCompareExchange(&s_fb_running, 1, 1)) {
        /* Four-second cadence covers the bounded 595-second host run. */
        if (series && captures < 150 && GetTickCount64() >= next_capture) {
            char path[512];
            const int n = snprintf(path, sizeof path, "%s%03u.bmp", series, captures);
            if (n > 0 && (size_t)n < sizeof path && xbox_FramebufferDumpBmp(path) == 0)
                ++captures;
            next_capture = GetTickCount64() + 4000;
        }
""")
        if args.trace_combat_wipe_event:
            burst_anchor = b"        /* Four-second cadence"
            burst = br"""        extern volatile LONG thirdage_transition_capture;
        static unsigned burst_frames;
        if (series && InterlockedCompareExchange(&thirdage_transition_capture, 1, 1) &&
            burst_frames < 180) {
            char path[512];
            const int n = snprintf(path, sizeof path, "%s-transition%03u.bmp", series, burst_frames);
            if (n > 0 && (size_t)n < sizeof path && xbox_FramebufferDumpBmp(path) == 0)
                ++burst_frames;
        }
"""
            assert proposed.count(burst_anchor) == 1
            proposed = proposed.replace(burst_anchor, burst + burst_anchor)
        actor_files[path] = (original_present, proposed)
    if args.trace_combat_wipe_event:
        guest = root / "src/recomp/gen/recomp_0011.c"
        original_guest, proposed = actor_files.get(guest, (None, None))
        if original_guest is None:
            original_guest = proposed = guest.read_bytes()
        bridge = root / "vendor/xboxrecomp/src/kernel/kernel_bridge.c"
        bridge_original = bridge.read_bytes()
        proposed, bridge_candidate = prepare_event_clear(proposed, bridge_original)
        actor_files[guest] = (original_guest, proposed)
        actor_files[bridge] = (bridge_original, bridge_candidate)
    if args.trace_nv2a_drain:
        kernel = root / "vendor/xboxrecomp/src/kernel"
        layout = kernel / "xbox_memory_layout.c"
        scan = kernel / "nv2a_pb_scan.c"
        for path, instrument in ((layout, instrument_layout), (scan, instrument_scan)):
            original_drain = path.read_bytes()
            actor_files[path] = (original_drain, instrument(original_drain))
    if args.trace_nv2a_timing and not args.trace_nv2a_geometry:
        raise SystemExit("--trace-nv2a-timing requires --trace-nv2a-geometry")
    if args.trace_nv2a_pixels and not args.trace_nv2a_geometry:
        raise SystemExit("--trace-nv2a-pixels requires --trace-nv2a-geometry")
    if args.trace_nv2a_geometry:
        path = root / "vendor/xboxrecomp/src/kernel/nv2a_pb_exec.c"
        original_geometry = path.read_bytes()
        geometry = instrument_geometry(original_geometry)
        if args.trace_nv2a_pixels:
            geometry = instrument_pixels(geometry)
        if args.trace_nv2a_timing:
            geometry = instrument_timing(geometry)
            scan = root / "vendor/xboxrecomp/src/kernel/nv2a_pb_scan.c"
            if scan in actor_files:
                original_scan, scan_candidate = actor_files[scan]
            else:
                original_scan = scan_candidate = scan.read_bytes()
            actor_files[scan] = (original_scan, instrument_scan_timing(scan_candidate))
        actor_files[path] = (original_geometry, geometry)
    if args.trace_eregion_matrix:
        candidate = b"#include <stdio.h>\n#include <stdlib.h>\n" + candidate
        for site, ret, branch, operands in (
            (b"0022e762", b"0022E767", b"computed", (b"esp + 0x20u", b"esi + 0x980u")),
            (b"0022e782", b"0022E787", b"direct", ()),
        ):
            marker = b"    PUSH32(esp, 0x" + ret + b"u); RECOMP_ABI_CALL(0x0022C3E0u,"
            if candidate.count(marker) != 1:
                raise SystemExit(f"Unexpected matrix upload anchor {ret!r}.")
            probe = [
                b"    {",
                b"        static __declspec(thread) unsigned records;",
                b"        static __declspec(thread) int armed;",
                b"        if (records < 128 &&",
                b"            ((MEM32(ecx + 12u) | MEM32(ecx + 28u) | MEM32(ecx + 44u)) & 0x7fffffffu) &&",
                b'            getenv("THIRDAGE_TRACE_MATRIX")) {',
                b'            const char *arm_path = getenv("THIRDAGE_DRAW_ARM_FILE");',
                b'            if (!armed && arm_path) {',
                b'                FILE *flag = fopen(arm_path, "rb");',
                b'                if (flag) {',
                b'                    fclose(flag);',
                b'                    armed = 1;',
                b'                }',
                b'            }',
                b'        }',
                b"        if (armed && records < 128 &&",
                b"            ((MEM32(ecx + 12u) | MEM32(ecx + 28u) | MEM32(ecx + 44u)) & 0x7fffffffu)) {",
                b"            ++records;",
                b'            fprintf(stderr, "[TA-MATRIX] site=' + site + b' branch=' + branch + b'");',
                b'            fprintf(stderr, " view_slot=%08x view=%08x active_entry=%08x timing=%08x,%08x",',
                b"                    (unsigned)MEM32(0x291174u),",
                b"                    (unsigned)MEM32(MEM32(0x27B5D8u)),",
                b"                    (unsigned)MEM32(0x2E1A5Cu),",
                b"                    (unsigned)MEM32(0x2F5108u), (unsigned)MEM32(0x2F512Cu));",
            ]
            for label, ptr in zip((b"matrix", b"left", b"right"), (b"ecx", *operands)):
                probe.extend((
                    b'            fputs(" ' + label + b'=", stderr);',
                    b"            for (unsigned word = 0; word < 16; ++word)",
                    b'                fprintf(stderr, "%s%08x", word ? "," : "",',
                    b"                        (unsigned)MEM32((" + ptr + b") + 4u * word));",
                ))
            probe.extend((b"            fputc('\\n', stderr);", b"        }", b"    }"))
            candidate = candidate.replace(marker, newline.join(probe) + newline + marker)
    try:
        for path, (_, replacement) in actor_files.items():
            path.write_bytes(replacement)
        if apu_original is not None:
            apu_source.write_bytes(apu_candidate)
        source.write_bytes(candidate)
        subprocess.run([
            args.cmake, "--build", str(root / "build-gameplay"), "--config", "Release",
            "--target", "third_age_recomp", "--parallel", "2",
        ], cwd=root, check=True)
    finally:
        for path, (previous, _) in actor_files.items():
            path.write_bytes(previous)
        source.write_bytes(original)
        if apu_original is not None:
            apu_source.write_bytes(apu_original)


if __name__ == "__main__":
    main()
