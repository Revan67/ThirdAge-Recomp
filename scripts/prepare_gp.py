"""Stage the guarded audio service and event handling in the build tree."""


def prepare_audio(root, original, apu_source):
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
    guard = (root / "src/gp_writer_guard.h").read_bytes()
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
               + (root / "src/gp_command_private_replay.h").read_bytes()
               + (root / "src/gp_binding_snapshot.h").read_bytes().replace(
                   b'#include "gp_command_live_frame.h"',
                   (root / "src/gp_command_live_frame.h").read_bytes()))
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
