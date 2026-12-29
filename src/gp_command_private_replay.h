/* Opt-in research replay. DMA is confined to stack-backed fixtures.
 * The offline event and timing models do not drive the live device. */
static uint8_t *thirdage_gp_command_resolve(void *opaque, uint32_t physical,
                                           size_t length, bool write)
{
    if (write && (physical < 0x8800 || (uint64_t)physical + length > 0x8818))
        return NULL;
    return mcpx_dsp_physical_lookup(opaque, 2, physical, length, write);
}

static DspExec *thirdage_gp_replay_command(const uint8_t *request, const uint8_t *pram,
                                       uint8_t result[24], DspOfflineProbe *saved_probe,
                                       DspDmaTimeline *saved_timeline)
{
    static const uint32_t command_nodes[] = {6, 0x12, 0xc, 0x18};
    static const uint32_t header[] = {0, 0x4e0, 0x1b98, 0x678, 3, 0};
    if (memcmp(request, header, sizeof(header))) return NULL;
    uint8_t scratch[0x4000] = {0};
    memcpy(scratch + 0x800, request, 0x2d78);
    uint32_t table[4][2] = {{0x8000}, {0x9000}, {0xa000}, {0xb000}};
    McpxDspPhysicalBinding bindings[] = {
        {0x1000, (uint8_t *)table, sizeof(table), false},
        {0x8000, scratch, sizeof(scratch), true},
    };

    DspExec *vm = dsp_exec_create(true);
    if (!vm) return NULL;
    bool ok = true;
    for (unsigned i = 0; ok && i < 2048; ++i)
        ok = dsp_exec_write(vm, 2, i, ta_audio_word(pram + i * 4));
    DspOfflineProbe probe = {
        .dma = {.vm = vm, .gp = true, .table = 0x1000, .max_sge = 3,
                .resolve = thirdage_gp_command_resolve, .opaque = bindings,
                .experimental_bit9 = true, .experimental_gp_59d2 = true, .effects_msb = true},
        .experimental_counter = true, .experimental_halt = true,
        .experimental_single_frame = true,
    };
    ok = ok && dsp_exec_set_peripherals(vm, dsp_offline_probe_read,
                                        dsp_offline_probe_write, &probe);
    DspDmaTimeline timeline = {0};
    DspExecSnapshot state = {0};
    unsigned transfers = 0;
    for (unsigned step = 0; ok && step < 30000 && state.pc != 0x171; ++step) {
        if (!dsp_offline_probe_step(&probe)) {
            ok = dsp_offline_probe_single_frame(&probe);
            continue;
        }
        const uint32_t previous_cycles = state.cycles;
        dsp_exec_snapshot(vm, &state);
        const unsigned serviced = probe.dma.serviced;
        ok = dsp_dma_timeline_tick(&timeline, &probe.dma, state.cycles - previous_cycles);
        if (ok && probe.dma.serviced != serviced && transfers < 4 &&
            timeline.node == command_nodes[transfers]) {
            ++transfers;
            ok = scratch[0x810] == (transfers == 4 ? 0 : 3);
        }
    }
    ok = ok && state.pc == 0x171 && !state.faulted && transfers == 4 &&
         ta_audio_gp_load_writeback_matches(request, scratch + 0x800);
    for (unsigned i = 0; ok && i < 0x4e0; ++i) {
        uint32_t word;
        ok = dsp_exec_read(vm, 2, 0x171 + i, &word) &&
             word == ta_audio_word(request + 0x18 + i * 4);
    }
    for (unsigned i = 0; ok && i < 0x678; ++i) {
        uint32_t word;
        ok = dsp_exec_read(vm, 0, 0x80 + i, &word) &&
             word == ta_audio_word(request + 0x1398 + i * 4);
    }
    /* The VM must never retain pointers into this function's fixture. */
    ok = ok && dsp_exec_set_peripherals(vm, NULL, NULL, NULL);
    if (ok) memcpy(result, scratch + 0x800, 24);
    fprintf(stderr, "[GP-COMMAND-EXEC] ok=%d pc=%06X instructions=%llu transfers=%u frames=%u reason=%s\n",
            ok, state.pc, (unsigned long long)state.instructions, transfers,
            probe.frame_events, state.reason);
    if (ok) {
        probe.dma.resolve = NULL;
        probe.dma.opaque = NULL;
        *saved_probe = probe;
        *saved_timeline = timeline;
        return vm;
    }
    dsp_exec_destroy(vm);
    return NULL;
}
