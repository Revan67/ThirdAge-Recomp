/* SPDX-License-Identifier: GPL-2.0-or-later
 * Private joined replay using the previously approved experimental profiles.
 * Mixed capture provenance. No live memory, hardware timing or host audio.
 */
#include "audio_command_load.h"
#include "apu_dsp_physical_map.h"
#include "dma_timeline.h"
#include "offline_probe.h"
#include "vp_shadow_conversion.h"
#include <stdio.h>

static void check(bool ok, const char *message)
{
    if (!ok) {
        fprintf(stderr, "%s\n", message);
        exit(1);
    }
}

static void read_exact(const char *path, void *bytes, size_t size)
{
    FILE *file = fopen(path, "rb");
    check(file != NULL, "Could not open input");
    bool valid = fread(bytes, 1, size, file) == size && fgetc(file) == EOF &&
                 !ferror(file);
    check(fclose(file) == 0 && valid, "Unexpected input size or read error");
}

enum WritebackChange { UNCHANGED, RESET, RELOCATED, RECYCLED, HEADER_CHANGED, PAYLOAD_CHANGED, REMAPPED };

typedef struct {
    McpxDspPhysicalBinding *physical;
    size_t physical_count;
    TaAudioGpPreparedLoad prepared;
    TaAudioGpBinding active;
    TaAudioResource installed;
    enum WritebackChange change;
    uint8_t publication[0x2d78];
    uint32_t scratch_read_start, scratch_read_end;
    uint32_t scratch_write_start, scratch_write_end;
    bool at_writeback;
    bool writeback_denied;
} ReplayBacking;

static uint8_t *resolve_physical(void *opaque, uint32_t physical, size_t length, bool write)
{
    ReplayBacking *backing = opaque;
    return mcpx_dsp_physical_lookup(backing->physical, backing->physical_count,
                                    physical, length, write);
}

static uint8_t *resolve(void *opaque, uint32_t physical, size_t length, bool write)
{
    ReplayBacking *backing = opaque;
    if (write && backing->at_writeback) {
        const uint32_t start = backing->prepared.binding.scratch + 0x800;
        if (physical < start || (uint64_t)physical + length > start + 24) {
            backing->writeback_denied = true;
            return NULL;
        }
    }
    if (write && backing->at_writeback && !backing->installed.loaded) {
        /* Inject a change after the payload reads, at the first reverse DMA write. */
        if (backing->change == RESET) ++backing->active.generation;
        if (backing->change == RELOCATED) backing->active.owner = 0x804d0810;
        if (backing->change == RECYCLED) ++backing->active.scratch_allocation;
        uint8_t *publication = resolve_physical(backing,
            backing->prepared.binding.scratch + 0x800, sizeof(backing->publication), false);
        if (!publication) return NULL;
        if (backing->change == HEADER_CHANGED) publication[20] ^= 1;
        /* Flip the byte discarded by 24-bit decode: decoded equality alone
         * cannot detect this change to the current guest request. */
        if (backing->change == PAYLOAD_CHANGED) publication[0x1b] ^= 1;
        if (memcmp(publication, backing->publication, sizeof(backing->publication))) {
            backing->writeback_denied = true;
            return NULL;
        }
        enum TaAudioResult result = ta_audio_install_bound_gp_load(
            &backing->installed, &backing->prepared, &backing->active,
            resolve_physical, backing);
        if (result != TA_AUDIO_STAGED) {
            backing->writeback_denied = result == TA_AUDIO_STALE;
            return NULL;
        }
    }
    uint8_t *bytes = resolve_physical(backing, physical, length, write);
    const TaAudioGpBinding *binding = &backing->prepared.binding;
    if (bytes && physical >= binding->scratch &&
        (uint64_t)physical + length <= (uint64_t)binding->scratch + binding->scratch_size) {
        uint32_t start = physical - binding->scratch;
        uint32_t end = start + (uint32_t)length;
        uint32_t *first = write ? &backing->scratch_write_start : &backing->scratch_read_start;
        uint32_t *last = write ? &backing->scratch_write_end : &backing->scratch_read_end;
        if (start < *first) *first = start;
        if (end > *last) *last = end;
    }
    return bytes;
}

/* Opt-in offline profile. No DSP word packing rule is selected. */
static bool zero_49e2(McpxDspDmaProbe *probe, uint32_t node,
                      const uint32_t words[7], bool commit)
{
    static const uint32_t exact[] = {0x401e, 0x49e2, 0x280, 0x1560, 0xb000, 0, 0xb000};
    if (!probe->gp || node != 0x1e || memcmp(words, exact, sizeof(exact)) ||
        probe->serviced >= 4096)
        return false;
    if (!commit) return true;
    for (unsigned i = 0; i < 0x280; ++i) {
        uint32_t value;
        if (!dsp_exec_read(probe->vm, 0, 0x1560 + i, &value) || value != 0)
            return false;
    }
    uint8_t zeros[0xa00] = {0};
    return mcpx_dsp_sg_transfer(probe->resolve, probe->opaque, probe->table,
                                probe->max_sge, 0xb000, zeros, sizeof(zeros), true);
}

int main(int argc, char **argv)
{
    const bool update_only = argc == 5 && !strcmp(argv[2], "--update-only");
    const bool nonzero_49e2 = argc == 8 && !strcmp(argv[7], "--reject-nonzero-49e2");
    const bool second_frame = argc == 8 && !strcmp(argv[7], "--zero-49e2-second-frame");
    const bool allow_49e2 = nonzero_49e2 || second_frame ||
        (argc == 8 && !strcmp(argv[7], "--zero-49e2"));
    if (allow_49e2) --argc;
    const bool sequence_update = argc == 7 && !strcmp(argv[4], "--sequence-update");
    const char *update_header_path = update_only ? argv[3] : sequence_update ? argv[5] : NULL;
    const char *update_payload_path = update_only ? argv[4] : sequence_update ? argv[6] : NULL;
    if (update_only) argc = 3;
    if (sequence_update) argc = 4;
    const char *result_path = NULL;
    if (argc == 5 && !strcmp(argv[2], "--command-only") &&
        !strcmp(argv[3], "--result")) {
        result_path = argv[4];
        argc = 3;
    }
    enum WritebackChange change = UNCHANGED;
    if (argc > 1 && !strcmp(argv[argc - 1], "--reset-writeback")) change = RESET;
    if (argc > 1 && !strcmp(argv[argc - 1], "--relocate-writeback")) change = RELOCATED;
    if (argc > 1 && !strcmp(argv[argc - 1], "--revoke-writeback")) change = RECYCLED;
    if (argc > 1 && !strcmp(argv[argc - 1], "--change-header")) change = HEADER_CHANGED;
    if (argc > 1 && !strcmp(argv[argc - 1], "--change-payload")) change = PAYLOAD_CHANGED;
    if (argc > 1 && !strcmp(argv[argc - 1], "--remap-writeback")) change = REMAPPED;
    if (change != UNCHANGED) --argc;
    const bool command_only = update_only || (argc == 3 && !strcmp(argv[2], "--command-only"));
    check(argc == 8 || argc == 4 || command_only,
          "Usage: audio_joined_test pram header program resource rings pool vp\n"
          "   or: audio_joined_test command-or-paired-capture --command-only [--result path]\n"
          "   or: audio_joined_test command-or-paired-capture --update-only header payload\n"
          "   or: audio_joined_test paired-capture pool vp [--sequence-update header payload]\n"
          "   or: audio_joined_test paired-capture pool vp [--reset-writeback|--relocate-writeback|--revoke-writeback|--change-header|--change-payload|--remap-writeback]");
    static uint8_t pram[8192], header[24], program[0x1380], resource[0x19e0];
    static uint8_t low[0x4000], rings[0x3000], pool[0x5d000], feedback[0x1000];
    static uint32_t table[105][2];
    struct { uint32_t header[12]; float samples[1024], peaks[32]; } vp;
    if (argc == 4 || command_only) {
        /* Publication bytes, then GP PRAM and SG-backed ring bytes. */
        static uint8_t paired[0x2d78 + 0x2000 + 0x3000];
        if (command_only) {
            FILE *capture = fopen(argv[1], "rb");
            check(capture != NULL, "Could not open command capture");
            const size_t length = fread(paired, 1, sizeof(paired), capture);
            const bool valid = (length == 0x4d78 || length == sizeof(paired)) &&
                               fgetc(capture) == EOF && !ferror(capture);
            check(fclose(capture) == 0 && valid, "Invalid command capture length");
        } else {
            read_exact(argv[1], paired, sizeof(paired));
        }
        memcpy(header, paired, sizeof(header));
        memcpy(program, paired + 0x18, sizeof(program));
        memcpy(resource, paired + 0x1398, sizeof(resource));
        memcpy(pram, paired + 0x2d78, sizeof(pram));
        if (!command_only) {
            memcpy(rings, paired + 0x4d78, sizeof(rings));
            read_exact(argv[2], pool, sizeof(pool));
            read_exact(argv[3], &vp, sizeof(vp));
        }
    } else {
        read_exact(argv[1], pram, sizeof(pram));
        read_exact(argv[2], header, sizeof(header));
        read_exact(argv[3], program, sizeof(program));
        read_exact(argv[4], resource, sizeof(resource));
        read_exact(argv[5], rings, sizeof(rings));
        read_exact(argv[6], pool, sizeof(pool));
        read_exact(argv[7], &vp, sizeof(vp));
    }
    check(command_only || (vp.header[0] == 0x31504656 && vp.header[1] == 1 &&
          vp.header[5] == 32 && vp.header[6] == 32), "Invalid VP capture");
    const uint32_t expected[] = {0, 0x4e0, 0x1b98, 0x678, 3, 0};
    check(!memcmp(header, expected, sizeof(header)), "Unexpected command-3 profile");
    memcpy(low + 0x800, header, sizeof(header));
    memcpy(low + 0x818, program, sizeof(program));
    memcpy(low + 0x1b98, resource, sizeof(resource));

    uint8_t update_header[24], update_payload[0x84 * 4];
    if (update_only || sequence_update) {
        const uint32_t expected_update[] = {0x32, 0x4e0, 0x1c60, 0x84, 2, 0};
        read_exact(update_header_path, update_header, sizeof(update_header));
        read_exact(update_payload_path, update_payload, sizeof(update_payload));
        check(!memcmp(update_header, expected_update, sizeof(update_header)),
              "Unexpected command-2 profile");
        if (update_only) {
            memcpy(low + 0x800, update_header, sizeof(update_header));
            memcpy(low + 0x1c60, update_payload, sizeof(update_payload));
        }
    }
    const uint32_t scratch = 0x01708000;
    const uint32_t pool_physical = 0x03000000;
    for (unsigned i = 0; i < 105; ++i)
        if (i < 4 || (i >= 8 && i < 11) || i >= 12)
            table[i][0] = scratch + i * 4096;
    McpxDspPhysicalBinding bindings[] = {
        {0x01714000, (uint8_t *)table, sizeof(table), false},
        {scratch, low, sizeof(low), true},
        {scratch + 0x8000, rings, sizeof(rings), true},
        {pool_physical, pool, sizeof(pool), true},
        {0x01704000, feedback, sizeof(feedback), true},
    };
    /* Keep the separate captured pool in its own synthetic physical span.
     * The relocated table sits at scratch PA + C000, so avoid aliasing it. */
    for (unsigned i = 12; i < 105; ++i)
        table[i][0] = pool_physical + (i - 12) * 4096;

    static ReplayBacking backing;
    backing.physical = bindings;
    /* Command-only replay exposes only the table and command scratch. */
    backing.physical_count = command_only ? 2 : allow_49e2 ? 5 : 4;
    if (allow_49e2) {
        table[11][0] = 0x01704000;
        memset(feedback, 0xa5, sizeof(feedback));
    }
    backing.change = change;
    backing.scratch_read_start = UINT32_MAX;
    backing.scratch_write_start = UINT32_MAX;
    memcpy(backing.publication, low + 0x800, sizeof(backing.publication));
    backing.active = (TaAudioGpBinding){1, 1, 2, 0x81708810,
                                        0x01714000, scratch, sizeof(low), 104};
    check(update_only || ta_audio_prepare_bound_gp_load(&backing.prepared, &backing.active,
                                        &backing.active, resolve_physical, &backing)
              == TA_AUDIO_STAGED,
          "Cannot prepare replay writeback binding");

    DspExec *vm = dsp_exec_create(true);
    check(vm != NULL, "Cannot create GP interpreter");
    for (unsigned i = 0; i < 2048; ++i)
        check(dsp_exec_write(vm, 2, i, ta_audio_word(pram + i * 4)), "PRAM seed failed");
    if (update_only) {
        /* Seed the already-loaded program. This tests transport from a
         * fresh bootstrap frame, independent of post-frame 49E2 handling. */
        for (unsigned i = 0; i < 0x4e0; ++i)
            check(dsp_exec_write(vm, 2, 0x171 + i, ta_audio_word(program + i * 4)),
                  "Command-2 effects program seed failed");
    }
    DspOfflineProbe p = {
        .dma = {.vm = vm, .gp = true, .table = 0x01714000, .max_sge = 104,
                .resolve = resolve, .opaque = &backing, .experimental_bit9 = true,
                .experimental_gp_59d2 = true, .effects_msb = true},
        .experimental_counter = true, .experimental_halt = true,
        .experimental_single_frame = true,
    };
    check(dsp_exec_set_peripherals(vm, dsp_offline_probe_read, dsp_offline_probe_write, &p),
          "Cannot attach offline peripherals");
    DspDmaTimeline timeline = {.extra_transfer = allow_49e2 ? zero_49e2 : NULL};
    bool copied_49e2 = false;
    unsigned update_transfers = 0;
    DspExecSnapshot s = {0};
    bool vp_published = false, entered = false, finished_effects = false;
    unsigned before_effects = 0, command_transfers = 0;
    const uint32_t command_nodes[] = {6, 0x12, 0xC, 0x18};
    for (unsigned i = 0; i < 100000; ++i) {
        if (!dsp_offline_probe_step(&p)) {
            if (!command_only && p.halt_requested && !vp_published) {
                for (unsigned word = 0; word < 1024; ++word) {
                    uint32_t sample;
                    check(vp_shadow_word(vp.samples[word], &sample) &&
                          dsp_exec_write(vm, 0, 0x1400 + word, sample), "VP seed failed");
                }
                vp_published = true;
            }
            if (dsp_offline_probe_single_frame(&p)) continue;
            if (allow_49e2 && copied_49e2 && p.halt_requested) {
                dsp_exec_snapshot(vm, &s);
                check(!s.faulted && low[0x810] == 2, "Unexpected state at next frame boundary");
                printf("Reached next frame wait at P:%X with command 2 still pending\n", s.pc);
                if (second_frame && s.pc == 0x2b && p.frame_events == 1 &&
                    !p.dma.running && !p.dma.failed) {
                    /* Same stimulus as the approved first-frame probe. */
                    p.dma.status |= 2;
                    p.halt_requested = false;
                    ++p.frame_events;
                    continue;
                }
                check(!second_frame, "Second event did not complete command 2");
                dsp_exec_destroy(vm);
                return 0;
            }
            dsp_exec_snapshot(vm, &s);
            fprintf(stderr, "Stopped at P:%X: %s\n", s.pc, s.reason);
            return 1;
        }
        uint32_t previous_cycles = s.cycles;
        dsp_exec_snapshot(vm, &s);
        unsigned serviced = p.dma.serviced;
        backing.at_writeback = !entered && command_transfers == 3;
        if (backing.at_writeback && change == REMAPPED)
            table[0][0] = scratch + 0x1000;
        if (!dsp_dma_timeline_tick(&timeline, &p.dma, s.cycles - previous_cycles)) {
            if (change != UNCHANGED && backing.writeback_denied &&
                timeline.node == 0x18 && p.dma.failed) {
                check(command_transfers == 3 && !entered && !backing.installed.loaded,
                      "Write rejection occurred outside the command completion");
                if (change == HEADER_CHANGED) header[20] ^= 1;
                check(!memcmp(low + 0x800, header, sizeof(header)),
                      "Revoked writeback modified the request header");
                if (change == PAYLOAD_CHANGED) program[3] ^= 1;
                check(!memcmp(low + 0x818, program, sizeof(program)) &&
                      !memcmp(low + 0x1b98, resource, sizeof(resource)),
                      "Rejected writeback modified the current program bytes");
                if (change == REMAPPED)
                    check(!memcmp(low + 0x1800, program + 0xfe8, 24),
                          "Rejected write touched the remapped destination");
                dsp_exec_destroy(vm);
                puts("Revoked command-3 writeback rejected with request header intact");
                return 0;
            }
            if (nonzero_49e2 && timeline.node == 0x1e && timeline.words[1] == 0x49e2) {
                for (unsigned i = 0; i < sizeof(feedback); ++i)
                    check(feedback[i] == 0xa5, "Rejected transfer changed destination");
                check(low[0x810] == 2, "Rejected transfer changed the command");
                puts("Nonzero sample rejected before destination write");
                dsp_exec_destroy(vm);
                return 0;
            }
            if (!allow_49e2 && change == UNCHANGED && finished_effects && s.pc == 0x12B && timeline.node == 0x1E &&
                timeline.words[1] == 0x49E2 && p.frame_events == 1 &&
                p.dma.failed && !p.dma.running && low[0x810] == (sequence_update ? 2 : 0)) {
                printf("Expected unsupported post-frame DMA at P:12B X:1E:");
                for (unsigned word = 0; word < 7; ++word)
                    printf(" %06X", timeline.words[word]);
                puts("");
                if (sequence_update) {
                    check(!memcmp(low + 0x800, update_header, sizeof(update_header)) &&
                          !memcmp(low + 0x1c60, update_payload, sizeof(update_payload)),
                          "Queued update bytes changed");
                    puts("Same-VM command 2 still pending at the post-frame DMA boundary");
                }
                dsp_exec_destroy(vm);
                return 0;
            }
            fprintf(stderr, "DMA stopped at P:%X node X:%X control %X\n",
                    s.pc, timeline.node, timeline.words[1]);
            return 1;
        }
        if (allow_49e2 && p.dma.serviced != serviced && timeline.node == 0x1e &&
            timeline.words[1] == 0x49e2) {
            check(!nonzero_49e2, "Nonzero test unexpectedly transferred");
            for (unsigned i = 0; i < sizeof(feedback); ++i)
                check(feedback[i] == (i < 0xa00 ? 0 : 0xa5), "Incorrect zero-only copy extent");
            copied_49e2 = true;
            printf("Exact 49E2 copied 2560 bytes at P:%X, command=%u\n", s.pc, low[0x810]);
        }
        const bool checking_update = update_only || (second_frame && p.frame_events == 2);
        if (checking_update) {
            if (p.dma.serviced != serviced) {
                static const uint32_t nodes[] = {6, 0xc, 0x18};
                static const uint32_t controls[] = {0x59e0, 0x59e0, 0x59e2};
                check(update_transfers < 3 && timeline.node == nodes[update_transfers] &&
                      timeline.words[1] == controls[update_transfers],
                      "Unexpected command-2 DMA sequence");
                ++update_transfers;
                check(low[0x810] == (update_transfers == 3 ? 0 : 2),
                      "Command-2 slot changed outside the expected writeback");
                printf("Command-2 DMA X:%X control %04X at P:%X\n",
                       timeline.node, timeline.words[1], s.pc);
            }
            if (update_transfers == 3) {
                memset(update_header + 16, 0, 4);
                check(!memcmp(low + 0x800, update_header, sizeof(update_header)),
                      "Unexpected command-2 writeback bytes");
                check(!memcmp(low + 0x1c60, update_payload, sizeof(update_payload)),
                      "Command-2 source changed");
                for (unsigned i = 0; i < 0x84; ++i) {
                    uint32_t word;
                    check(dsp_exec_read(vm, 0, 0xb2 + i, &word) &&
                          word == ta_audio_word(update_payload + i * 4),
                          "Original transport did not place command-2 X word");
                }
                printf("Original command-2 writeback and payload verified at P:%X after %llu instructions (%u frame events)\n",
                       s.pc, (unsigned long long)s.instructions, p.frame_events);
                dsp_exec_destroy(vm);
                return 0;
            }
            continue;
        }
        if (!entered && p.dma.serviced != serviced && command_transfers < 4 &&
            timeline.node == command_nodes[command_transfers]) {
            ++command_transfers;
            check(low[0x810] == (command_transfers == 4 ? 0 : 3),
                  "Command slot changed outside the expected writeback");
        }
        if (!entered && s.pc == 0x171) {
            check(command_transfers == 4 && backing.installed.loaded, "Ordered command transfer sequence missing");
            check(ta_audio_gp_load_writeback_matches(header, low + 0x800),
                  "Original header writeback missing");
            uint8_t altered[24];
            memcpy(altered, low + 0x800, sizeof(altered));
            for (size_t byte = 0; byte < sizeof(altered); ++byte) {
                altered[byte] ^= 1;
                check(!ta_audio_gp_load_writeback_matches(header, altered),
                      "Accepted altered command-3 writeback");
                altered[byte] ^= 1;
            }
            check(!ta_audio_gp_load_writeback_matches(low + 0x800, altered),
                  "Accepted writeback for an already cleared command");
            for (unsigned word = 0; word < 0x4e0; ++word) {
                uint32_t value;
                check(dsp_exec_read(vm, 2, 0x171 + word, &value) &&
                      value == ta_audio_word(program + word * 4), "Installed P differs");
            }
            for (unsigned word = 0; word < 0x678; ++word) {
                uint32_t value;
                check(dsp_exec_read(vm, 0, 0x80 + word, &value) &&
                      value == ta_audio_word(resource + word * 4), "Installed X differs");
            }
            if (sequence_update) {
                memcpy(low + 0x800, update_header, sizeof(update_header));
                memcpy(low + 0x1c60, update_payload, sizeof(update_payload));
                puts("Queued actual command 2 at command-3 P:171 handoff");
            }
            entered = true;
            before_effects = p.dma.serviced;
            printf("Original command-3 transfers and private writeback verified at P:171\n");
            if (command_only) {
                /* Apply only the verified completion word to a separate
                 * pending request. It models the guest-visible destination,
                 * independently of the private interpreter scratch. */
                uint8_t current[0x2d78];
                memcpy(current, backing.publication, sizeof(current));
                check(ta_audio_gp_load_can_publish(current, backing.publication,
                                                   sizeof(current), low + 0x800) &&
                      !memcmp(current, backing.publication, sizeof(current)),
                      "Read-only publication check changed request or rejected valid completion");
                check(!ta_audio_gp_load_can_publish(current, backing.publication,
                                                    sizeof(current) - 1, low + 0x800),
                      "Accepted truncated request at publication");
                check(ta_audio_gp_load_publish_private(current, backing.publication,
                                                       sizeof(current), low + 0x800),
                      "Could not publish verified completion to private destination");
                check(!memcmp(current, low + 0x800, 24) &&
                      !memcmp(current + 24, backing.publication + 24, sizeof(current) - 24),
                      "Publication changed bytes outside the completion word");
                check(!ta_audio_gp_load_publish_private(current, backing.publication,
                                                        sizeof(current), low + 0x800),
                      "Published duplicate completion");
                memcpy(current, backing.publication, sizeof(current));
                current[sizeof(current) - 1] ^= 1;
                check(!ta_audio_gp_load_publish_private(current, backing.publication,
                                                        sizeof(current), low + 0x800) &&
                      !memcmp(current, backing.publication, sizeof(current) - 1) &&
                      current[sizeof(current) - 1] ==
                          (backing.publication[sizeof(current) - 1] ^ 1),
                      "Published over changed request");
                if (result_path) {
                    /* Private handoff: exact command capture followed by the
                     * original handler's six-word DMA result. */
                    FILE *result = fopen(result_path, "wbx");
                    check(result != NULL, "Could not create private command result");
                    const bool written =
                        fwrite(backing.publication, sizeof(backing.publication), 1, result) == 1 &&
                        fwrite(pram, sizeof(pram), 1, result) == 1 &&
                        fwrite(low + 0x800, 24, 1, result) == 1;
                    check(fclose(result) == 0 && written, "Incomplete private command result");
                }
                printf("Scratch DMA read extent [%04X,%04X), write extent [%04X,%04X)\n",
                       backing.scratch_read_start, backing.scratch_read_end,
                       backing.scratch_write_start, backing.scratch_write_end);
                printf("Command-only stop: %llu instructions, %u frame events\n",
                       (unsigned long long)s.instructions, p.frame_events);
                dsp_exec_destroy(vm);
                return 0;
            }
        }
        if (entered && !finished_effects && s.pc == 0x650 &&
            p.dma.serviced == before_effects + 45) {
            printf("Same VM reached P:650 after %u effects descriptors (%llu instructions)\n",
                   p.dma.serviced - before_effects, (unsigned long long)s.instructions);
            finished_effects = true;
            if (nonzero_49e2)
                check(dsp_exec_write(vm, 0, 0x1560, 1), "Cannot seed nonzero rejection test");
        }
    }
    check(false, "Joined replay instruction budget exhausted");
    return 1;
}
