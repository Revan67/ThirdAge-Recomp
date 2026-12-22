#include "audio_command_load.h"
#include "apu_dsp_physical_map.h"
#include "apu_dsp_dma_probe.h"
#include "dsp_exec.h"
#include <stdio.h>
#include <stdlib.h>

static void require(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "%s\n", message);
        exit(1);
    }
}

static void read_capture(const char *path, unsigned char *bytes, size_t count)
{
    FILE *file = fopen(path, "rb");
    require(file != NULL, "Cannot open capture");
    require(fread(bytes, 1, count, file) == count, "Short capture");
    require(fclose(file) == 0, "Cannot close capture");
}

static unsigned step_to(DspExec *vm, uint32_t stop_pc, unsigned budget)
{
    DspExecSnapshot snapshot;
    dsp_exec_snapshot(vm, &snapshot);
    unsigned steps = 0;
    while (snapshot.pc != stop_pc) {
        require(steps++ < budget, "Pre-transfer instruction budget exhausted");
        if (!dsp_exec_step(vm)) {
            fprintf(stderr, "Interpreter stopped at P:%X\n", (unsigned)snapshot.pc);
            exit(1);
        }
        dsp_exec_snapshot(vm, &snapshot);
    }
    return steps;
}

static void check_first_transfer(DspExec *vm)
{
    /* P4D1 submits X:1CD through P649. P626 is the first MMIO instruction.
     * This descriptor also appears in the historical bounded shadow run. */
    const uint32_t expected[] = {0x1d4, 0x4bd0, 0x10, 0x2f8, 0x5b20, 0xc000, 0x5dbf};
    for (unsigned i = 0; i < sizeof(expected)/sizeof(expected[0]); ++i) {
        uint32_t word;
        require(dsp_exec_read(vm, 0, 0x1cd + i, &word), "Cannot read descriptor");
        if (word != expected[i]) {
            fprintf(stderr, "X:%X expected %06X, read %06X\n", 0x1cd + i,
                    expected[i], word);
            exit(1);
        }
    }
}

static uint8_t *resolve_scratch(void *opaque, uint32_t physical, size_t length, bool write);
static void replay_frame(DspExec *vm, uint8_t *pool, const TaAudioResource *loaded,
                         bool exercise_update, const uint8_t *captured_update)
{
    static uint8_t initial_pool[0x5d000];
    memcpy(initial_pool, pool, sizeof(initial_pool));
    uint32_t table[105][2] = {{0}};
    for (unsigned page = 12; page < 105; ++page)
        table[page][0] = page * 0x1000;
    McpxDspPhysicalBinding bindings[] = {
        {0x1000, (uint8_t *)table, sizeof(table), false},
        {0xc000, pool, 0x5d000, true},
    };
    McpxDspDmaProbe dma = {
        .vm = vm, .gp = true, .effects_msb = true, .table = 0x1000,
        .max_sge = 104, .resolve = resolve_scratch, .opaque = bindings,
    };
    require(dsp_exec_set_peripherals(vm, mcpx_dsp_dma_probe_read,
                                    mcpx_dsp_dma_probe_write, &dma),
            "Cannot attach offline DMA controller");
    DspExecSnapshot snapshot;
    dsp_exec_snapshot(vm, &snapshot);
    uint32_t jsr;
    require(dsp_exec_read(vm, 2, 0, &jsr), "Cannot read diagnostic JSR");
    for (unsigned entry = 2; entry <= 4; entry += 2) {
        require(dsp_exec_write(vm, 2, entry, jsr) &&
                dsp_exec_write(vm, 2, entry + 1, 0x171),
                "Cannot install next diagnostic frame entry");
    }
    unsigned frames = 0, previous_serviced = 0;
    bool update_reached = false;
    for (unsigned steps = 0; steps < 50000; ++steps) {
        uint32_t pc = snapshot.pc;
        if (pc == 0x319 && frames == 1)
            update_reached = true;
        if (pc == 0x650) {
            unsigned changed = 0;
            for (size_t i = 0; i < sizeof(initial_pool); ++i)
                changed += pool[i] != initial_pool[i];
            require(dma.serviced - previous_serviced == 45,
                    "Unexpected descriptor count for effects frame");
            previous_serviced = dma.serviced;
            printf("Effects frame %u reached P:650, serviced %u total descriptors, changed %u pool bytes\n",
                   ++frames, dma.serviced, changed);
            if (exercise_update && frames == 1) {
                TaAudioResource update = *loaded;
                const uint32_t header[] = {0x32, 0x4e0, 0x1c60, 0x84, 2, 0};
                uint8_t payload[0x84 * 4];
                /* Use current DSP values for the unknown command-2 payload.
                 * Only the update flag is changed by this fixture. */
                if (captured_update)
                    memcpy(payload, captured_update, sizeof(payload));
                for (unsigned i = 0; !captured_update && i < 0x84; ++i) {
                    uint32_t word;
                    require(dsp_exec_read(vm, 0, 0xb2 + i, &word),
                            "Cannot read parameter word");
                    if (i == 0) {
                        require(!(word & 4), "Unexpected pending update");
                        word |= 4;
                    }
                    for (unsigned byte = 0; byte < 4; ++byte)
                        payload[i*4 + byte] = (uint8_t)(word >> (8*byte));
                }
                require(ta_audio_stage(&update, loaded->generation, loaded->owner,
                                       header, NULL, 0, payload, sizeof(payload)) == TA_AUDIO_STAGED,
                        "Cannot stage command-2 parameter range");
                for (unsigned i = 0xb2; i <= 0x135; ++i)
                    require(dsp_exec_write(vm, 0, i, update.x[i]),
                            "Cannot install staged parameter word");
            }
            if (exercise_update && frames == 2) {
                uint32_t flags;
                require(update_reached && dsp_exec_read(vm, 0, 0xb2, &flags) && !(flags & 4),
                        "Parameter update was not consumed");
                puts("Second frame ran P:319 and consumed the update flag");
            }
            if (frames == 3) {
                uint32_t digest = 2166136261u;
                for (size_t i = 0; i < sizeof(initial_pool); ++i)
                    digest = (digest ^ pool[i]) * 16777619u;
                printf("Final scratch checksum: %08X\n", digest);
                return;
            }
        }
        if (!dsp_exec_step(vm)) {
            dsp_exec_snapshot(vm, &snapshot);
            fprintf(stderr, "Effects replay stopped at P:%X: %s\n", pc, snapshot.reason);
            exit(1);
        }
        dsp_exec_snapshot(vm, &snapshot);
        /* Service after the original running-bit poll observes START. */
        if (pc == 0x63a && snapshot.pc != pc && dma.running) {
            while (dma.running) {
                uint32_t node = dma.next, control = 0, offset = 0, base = 0;
                require(dsp_exec_read(vm, 0, node + 1, &control) &&
                        dsp_exec_read(vm, 0, node + 4, &offset) &&
                        dsp_exec_read(vm, 0, node + 5, &base),
                        "Cannot inspect DMA descriptor");
                printf("DMA P:%X X:%X control %X scratch %X\n", pc, node, control, base + offset);
                uint32_t count, data, limit;
                require(dsp_exec_read(vm, 0, node + 2, &count) &&
                        dsp_exec_read(vm, 0, node + 3, &data) &&
                        dsp_exec_read(vm, 0, node + 6, &limit) &&
                        offset <= limit && limit < sizeof(initial_pool) &&
                        base >= 0xc000 &&
                        (uint64_t)base + limit < 0xc000 + sizeof(initial_pool),
                        "DMA descriptor exceeds captured pool");
                require(mcpx_dsp_dma_probe_service(&dma), "Unsupported or unbacked DMA descriptor");
                for (uint32_t word = 0; word < count; ++word) {
                    uint32_t expected = 0;
                    require(dsp_exec_read(vm, 0, data + word, &expected),
                            "Cannot read transferred DSP word");
                    for (unsigned byte = 0; byte < 4; ++byte) {
                        size_t index = base - 0xc000 + (offset + 4*word + byte) % (limit + 1);
                        if (byte || control == 0x4bd2)
                            require(pool[index] == (byte ? (uint8_t)(expected >> (8*(byte-1))) : 0),
                                    "Scratch and DSP payload differ");
                    }
                }
            }
            require(dma.status & 0x80, "DMA completed without EOL");
        }
    }
    require(0, "Effects replay instruction budget exhausted");
}

static void compare_state(const unsigned char *boot, const TaAudioResource *loaded,
                          uint32_t flags,
                          uint32_t stop_pc, uint32_t *initialized_x, uint8_t *pool,
                          bool exercise_update, const uint8_t *captured_update)
{
    uint32_t expected[0x1000] = {0};
    DspExec *vm = dsp_exec_create(true);
    require(vm != NULL, "Cannot create interpreter");
    require(dsp_exec_write(vm, 2, 0, ta_audio_word(boot)), "Cannot write JSR");
    require(dsp_exec_write(vm, 2, 1, 0x195), "Cannot set diagnostic entry");
    for (unsigned i = 0; i < loaded->program_words; ++i)
        require(dsp_exec_write(vm, 2, 0x171 + i, loaded->program[0x171 + i]),
                "Cannot load effects program");
    if (stop_pc == 0x5d8)
        memcpy(expected, initialized_x, sizeof(expected));
    else
        memcpy(expected, loaded->x, sizeof(expected));
    expected[0xb2] = flags;
    for (unsigned i = 0; i < 0x1000; ++i)
        require(dsp_exec_write(vm, 0, i, expected[i]), "Cannot load X memory");

    if (stop_pc == 0x51b) {
        const uint32_t coefficients[] = {
            0x424778, 0x4b40e6, 0x424778, 0x23eb20, 0xdcbab6,
            0x424778, 0x045b75, 0x424778, 0x117de1, 0x8f1750
        };
        expected[0xb2] |= 1;
        expected[0xd8] = expected[0xae];
        for (unsigned i = 0xda; i <= 0xf2; i += 2)
            expected[i] = (expected[i-2] + expected[i-1] + 1) & 0xffffff;
        for (unsigned i = 0; i < 10; ++i)
            expected[0x161 + i] = coefficients[i];
        for (unsigned i = 0; i < 6; ++i)
            expected[0x2a6 + i] = expected[0x111 + i];
        expected[0x2bc] = 0xffffff;
        expected[0x2ad] = 0;
        expected[0x2ac] = 0;
    } else if (stop_pc == 0x5d8) {
        expected[0xb2] &= ~4u;
        expected[0x2bc] = 0;
        expected[0x2ad] = 0;
        expected[0x2ac] = 1;
    }
    if (stop_pc != 0x335) {
        for (unsigned i = 0; i < 31; ++i)
            expected[0xb9 + i] = (expected[0xb9] + 0x10*i) & 0xffffff;
    }

    const unsigned steps = step_to(vm, stop_pc, 1000);
    for (unsigned i = 0; i < 0x1000; ++i) {
        uint32_t actual;
        require(dsp_exec_read(vm, 0, i, &actual), "Cannot inspect X memory");
        if (actual != expected[i]) {
            fprintf(stderr, "P:%X X:%X expected %06X, read %06X\n",
                    stop_pc, i, expected[i], actual);
            exit(1);
        }
    }
    printf("P:%X after %u instructions, all 4096 X words match\n", stop_pc, steps);
    if (stop_pc == 0x51b) {
        const unsigned setup_steps = step_to(vm, 0x335, 4000);
        for (unsigned i = 0; i < 0x1000; ++i)
            require(dsp_exec_read(vm, 0, i, &initialized_x[i]), "Cannot snapshot initialized X memory");
        const unsigned submit_steps = step_to(vm, 0x626, 20);
        check_first_transfer(vm);
        for (unsigned node = 0x1cd, count = 0; count < 31; ++count) {
            uint32_t descriptor[7];
            for (unsigned field = 0; field < 7; ++field)
                require(dsp_exec_read(vm, 0, node + field, &descriptor[field]),
                        "Cannot inspect initialized descriptor chain");
            printf("Descriptor %03X:", node);
            for (unsigned field = 0; field < 7; ++field)
                printf(" %06X", descriptor[field]);
            printf("\n");
            if (descriptor[0] == 0x4000) {
                require(count == 30, "Unexpected descriptor chain length");
                break;
            }
            require(descriptor[0] == node + 7 && count < 30,
                    "Unexpected descriptor chain link");
            node = descriptor[0];
        }
        if (pool) replay_frame(vm, pool, loaded, exercise_update, captured_update);
        printf("Initialization reaches P:335 in %u more instructions, then P:626 "
               "in %u with the historical first descriptor\n", setup_steps, submit_steps);
    } else if (stop_pc == 0x5d8) {
        const unsigned update_steps = step_to(vm, 0x335, 4000);
        printf("Parameter update reaches P:335 in %u more instructions\n", update_steps);
    }
    dsp_exec_destroy(vm);
}

static uint8_t *resolve_scratch(void *opaque, uint32_t physical, size_t length, bool write)
{
    return mcpx_dsp_physical_lookup(opaque, 2, physical, length, write);
}

int main(int argc, char **argv)
{
    unsigned char boot[4], program[0x4e0 * 4], resource[0x678 * 4];
    uint32_t initialized_x[0x1000];
    require(argc >= 4 && argc <= 6,
            "Usage: audio_effect_state_test pram program resource [pool [update]]");
    static uint8_t pool[0x5d000];
    if (argc >= 5) read_capture(argv[4], pool, sizeof(pool));
    read_capture(argv[1], boot, sizeof(boot));
    read_capture(argv[2], program, sizeof(program));
    read_capture(argv[3], resource, sizeof(resource));
    /* Reconstruct the captured scratch layout in four private SG pages. */
    uint8_t table[32] = {0,0x80,0x70,1,0,0,0,0, 0,0x90,0x70,1,0,0,0,0,
                         0,0xa0,0x70,1,0,0,0,0, 0,0xb0,0x70,1,0,0,0,0};
    uint8_t scratch[0x4000] = {0};
    const uint8_t header[] = {0,0,0,0, 0xe0,4,0,0, 0x98,0x1b,0,0,
                              0x78,6,0,0, 3,0,0,0, 0,0,0,0};
    memcpy(scratch + 0x800, header, sizeof(header));
    memcpy(scratch + 0x818, program, sizeof(program));
    memcpy(scratch + 0x1b98, resource, sizeof(resource));
    McpxDspPhysicalBinding bindings[] = {
        {0x1000, table, sizeof(table), false},
        {0x01708000, scratch, sizeof(scratch), false},
    };
    const TaAudioGpBinding binding = {
        .generation = 1, .table_allocation = 1, .scratch_allocation = 2,
        .owner = 0x81708810, .table = bindings[0].physical,
        .scratch = bindings[1].physical, .scratch_size = sizeof(scratch), .max_sge = 3,
    };
    TaAudioGpPreparedLoad prepared = {0};
    TaAudioResource loaded = {0};
    require(ta_audio_prepare_bound_gp_load(&prepared, &binding, &binding,
                                           resolve_scratch, bindings) == TA_AUDIO_STAGED,
            "Cannot prepare captured command 3");
    require(ta_audio_install_bound_gp_load(&loaded, &prepared, &binding,
                                           resolve_scratch, bindings) == TA_AUDIO_STAGED,
            "Cannot install captured command 3");
    require(!memcmp(scratch + 0x800, header, sizeof(header)),
            "Host installation altered the private command header");
    compare_state(boot, &loaded, 2, 0x51b, initialized_x, argc >= 5 ? pool : NULL, false, NULL);
    if (argc >= 5) {
        /* Synthetic format-2 input at the first descriptor's source. */
        read_capture(argv[4], pool, sizeof(pool));
        pool[0x5b23] ^= 0x40;
        puts("Replaying with a marked scratch sample");
        compare_state(boot, &loaded, 2, 0x51b, initialized_x, pool, false, NULL);
        read_capture(argv[4], pool, sizeof(pool));
        puts("Replaying with a synthetic update before the second frame");
        compare_state(boot, &loaded, 2, 0x51b, initialized_x, pool, true, NULL);
    }
    if (argc == 6) {
        uint8_t update[0x84 * 4];
        read_capture(argv[4], pool, sizeof(pool));
        read_capture(argv[5], update, sizeof(update));
        puts("Replaying with the supplied captured update before the second frame");
        compare_state(boot, &loaded, 2, 0x51b, initialized_x, pool, true, update);
        read_capture(argv[4], pool, sizeof(pool));
        pool[0x5b23] ^= 0x40;
        puts("Replaying with the supplied captured update and a marked scratch sample");
        compare_state(boot, &loaded, 2, 0x51b, initialized_x, pool, true, update);
    }
    compare_state(boot, &loaded, 7, 0x5d8, initialized_x, NULL, false, NULL);
    compare_state(boot, &loaded, 3, 0x335, initialized_x, NULL, false, NULL);
    return 0;
}
