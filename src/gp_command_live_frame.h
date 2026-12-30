/* Guarded GP frames for the current audio mapping. */
typedef struct {
    bool enabled, waiting;
    unsigned updates;
    uint32_t owner, scratch, table, table_va, limit;
    volatile long long *writers;
    DspOfflineProbe probe;
    DspDmaTimeline timeline;
} TaGpLiveFrame;

static TaGpLiveFrame ta_gp_live;

typedef struct {
    uint32_t table[105][2];
    uint8_t data[0x69000];
    bool second;
} TaGpLiveBacking;

static uint8_t *thirdage_gp_live_resolve(void *opaque, uint32_t physical,
                                        size_t length, bool write)
{
    TaGpLiveBacking *backing = opaque;
    McpxDspPhysicalBinding bindings[] = {
        {0x1000, (uint8_t *)backing->table, sizeof(backing->table), false},
        {0x1000000, backing->data, 0x4000, backing->second},
        {0x1008000, backing->data + 0x8000, 0x61000, !backing->second},
    };
    if (write && backing->second &&
        (physical < 0x1000800 || (uint64_t)physical + length > 0x1000818))
        return NULL;
    return mcpx_dsp_physical_lookup(bindings, 3, physical, length, write);
}

static bool thirdage_gp_live_zero(McpxDspDmaProbe *probe, uint32_t node,
                                  const uint32_t words[7], bool commit)
{
    static const uint32_t exact[] = {0x401e, 0x49e2, 0x280, 0x1560, 0xb000, 0, 0xb000};
    if (!probe->gp || node != 0x1e || memcmp(words, exact, sizeof(exact)) ||
        probe->serviced >= 4096)
        return false;
    if (!commit) return true;
    for (unsigned i = 0; i < 0x280; ++i) {
        uint32_t value;
        if (!dsp_exec_read(probe->vm, 0, 0x1560 + i, &value) || value) {
            fprintf(stderr, "[GP-LIVE] 49E2 rejected source X:%04X\n", 0x1560 + i);
            return false;
        }
    }
    uint8_t zero[0xa00] = {0};
    return mcpx_dsp_sg_transfer(probe->resolve, probe->opaque, probe->table,
                               probe->max_sge, 0xb000, zero, sizeof(zero), true);
}

static uint8_t *thirdage_gp_guest_span(MCPXAPUState *d, uint32_t va, uint32_t size)
{
    uint64_t end = (uint64_t)va + size;
    if ((va >= 0x10000 && end <= 0x4000000) ||
        (va >= 0x80000000 && end <= 0x84000000))
        return d->ram_ptr + va;
    return NULL;
}

static bool thirdage_gp_read_word(MCPXAPUState *d, uint32_t va, uint32_t *word)
{
    const uint8_t *span = thirdage_gp_guest_span(d, va, 4);
    if (!span) return false;
    memcpy(word, span, 4);
    return true;
}

static bool thirdage_gp_live_backing(MCPXAPUState *d, TaGpLiveFrame *live,
                                     TaGpLiveBacking *backing, uint8_t *output[3])
{
    uint32_t records[16];
    memcpy(records, d->ram_ptr + 0x225418, sizeof(records));
    if (live->limit != 105 || d->regs[NV_PAPU_GPSADDR] != live->table ||
        d->regs[NV_PAPU_GPSMAXSGE] != live->limit ||
        records[4] != live->owner || records[5] != live->scratch ||
        records[6] != 0xc000 || records[7] != 1 ||
        records[8] != live->table_va || records[9] != live->table ||
        records[10] != 0x1060 || records[11] ||
        records[2] != 0x1000 || records[3] != 1 ||
        records[14] != 0x13000 || records[15] != 1 ||
        records[0] < 0x80000000 || records[0] - 0x80000000 != records[1] ||
        records[12] < 0x80000000 || records[12] > 0x83fed000 ||
        records[12] - 0x80000000 != records[13])
        return false;

    uint32_t interface, audio, dsp, scratch, state[8];
    if (!thirdage_gp_read_word(d, 0x3023d8, &interface) ||
        !thirdage_gp_guest_span(d, interface, 8) ||
        !thirdage_gp_read_word(d, interface + 4, &audio) ||
        !thirdage_gp_guest_span(d, audio, 0x18) ||
        !thirdage_gp_read_word(d, audio + 0x14, &dsp) ||
        !thirdage_gp_guest_span(d, dsp, 12) ||
        !thirdage_gp_read_word(d, dsp + 8, &scratch))
        return false;
    const uint8_t *object = thirdage_gp_guest_span(d, scratch, sizeof(state));
    if (!object) return false;
    memcpy(state, object, sizeof(state));
    if (state[0] != 524 || state[1] != 512 || state[2] != 1 ||
        state[4] != 0x225428 || state[7] != 0x5d000 ||
        state[5] < 0x10000 || (uint64_t)state[5] + state[7] > 0x4000000)
        return false;

    const uint8_t *entries = dsp_resolve(d, live->table, sizeof(backing->table), false);
    uint8_t *header = thirdage_gp_guest_span(d, live->owner, 0x4000);
    output[0] = thirdage_gp_guest_span(d, records[12] + 0x10000, 0x3000);
    output[1] = thirdage_gp_guest_span(d, records[0], 0x1000);
    output[2] = thirdage_gp_guest_span(d, state[5], state[7]);
    if (!entries || !header || !output[0] || !output[1] || !output[2] ||
        entries != thirdage_gp_guest_span(d, live->table_va, sizeof(backing->table)) ||
        dsp_resolve(d, live->scratch, 0x4000, false) != header ||
        dsp_resolve(d, records[13] + 0x10000, 0x3000, false) != output[0] ||
        dsp_resolve(d, records[1], 0x1000, false) != output[1])
        return false;

    for (unsigned page = 0; page < 105; ++page) {
        uint32_t expected;
        if (page < 4) expected = live->scratch + page * 4096;
        else if (page < 8) continue;
        else if (page < 11) expected = records[13] + 0x10000 + (page - 8) * 4096;
        else if (page == 11) expected = records[1];
        else expected = state[5] + (page - 12) * 4096;
        uint32_t entry[2];
        memcpy(entry, entries + page * 8, sizeof(entry));
        if (entry[0] != expected || entry[1]) return false;
        backing->table[page][0] = 0x1000000 + page * 4096;
    }
    memcpy(backing->data, header, 0x4000);
    memcpy(backing->data + 0x8000, output[0], 0x3000);
    memcpy(backing->data + 0xb000, output[1], 0x1000);
    memcpy(backing->data + 0xc000, output[2], 0x5d000);
    return true;
}

static bool thirdage_gp_live_execute(TaGpLiveFrame *live, TaGpLiveBacking *backing,
                                    float mixbins[32][32], DspExecSnapshot *state)
{
    DspOfflineProbe *probe = &live->probe;
    DspDmaTimeline *timeline = &live->timeline;
    DspExec *vm = probe->dma.vm;
    if (backing->second) {
        if (!probe->halt_requested || probe->frame_events != live->updates + 1 || state->pc != 0x2b)
            return false;
        probe->dma.status |= 2;
        probe->halt_requested = false;
        ++probe->frame_events;
    }
    /* Keep the VP input already supplied to a frame when continuing
     * after that frame's command writeback. */
    if (backing->second || state->pc == 0x171) {
        for (unsigned bin = 0; bin < 32; ++bin)
            for (unsigned sample = 0; sample < 32; ++sample) {
                uint32_t word;
                if (!vp_shadow_word(mixbins[bin][sample], &word) ||
                    !dsp_exec_write(vm, 0, 0x1400 + bin * 32 + sample, word))
                    return false;
            }
    }
    probe->dma.table = 0x1000;
    probe->dma.max_sge = 104;
    probe->dma.resolve = thirdage_gp_live_resolve;
    probe->dma.opaque = backing;
    timeline->extra_transfer = backing->second ? NULL : thirdage_gp_live_zero;
    if (!dsp_exec_set_peripherals(vm, dsp_offline_probe_read, dsp_offline_probe_write, probe))
        return false;
    unsigned transfers = 0;
    bool effects_done = false, zero_copied = false, ok = false;
    unsigned ring_transfers = 0;
    const unsigned initial_serviced = probe->dma.serviced;
    static const uint32_t nodes[] = {6, 0xc, 0x18};
    static const uint32_t controls[] = {0x59e0, 0x59e0, 0x59e2};
    for (unsigned step = 0; step < 16000; ++step) {
        uint32_t previous_cycles = state->cycles;
        if (!dsp_offline_probe_step(probe)) {
            dsp_exec_snapshot(vm, state);
            ok = !backing->second && probe->halt_requested && state->pc == 0x2b &&
                 effects_done && ring_transfers == 6 && zero_copied &&
                 !state->faulted && transfers == 52;
            break;
        }
        dsp_exec_snapshot(vm, state);
        unsigned before = probe->dma.serviced;
        if (!dsp_dma_timeline_tick(timeline, &probe->dma, state->cycles - previous_cycles))
            break;
        if (!backing->second && state->pc == 0x650 &&
            probe->dma.serviced - initial_serviced == 45)
            effects_done = true;
        if (before == probe->dma.serviced) continue;
        transfers = probe->dma.serviced - initial_serviced;
        if (!backing->second) {
            if (effects_done && timeline->words[1] == 0x59d2) ++ring_transfers;
            if (timeline->extra && timeline->node == 0x1e)
                zero_copied = effects_done && ring_transfers == 6;
        } else {
            if (transfers > 3 || timeline->node != nodes[transfers - 1] ||
                timeline->words[1] != controls[transfers - 1] ||
                backing->data[0x810] != (transfers == 3 ? 0 : 2))
                break;
            if (transfers == 3) {
                ok = true;
                for (unsigned i = 0; ok && i < 0x84; ++i) {
                    uint32_t word;
                    ok = dsp_exec_read(vm, 0, 0xb2 + i, &word) &&
                         word == ta_audio_word(backing->data + 0x1c60 + i * 4);
                }
                break;
            }
        }
    }
    dsp_exec_set_peripherals(vm, NULL, NULL, NULL);
    probe->dma.opaque = NULL;
    fprintf(stderr, "[GP-LIVE] frame=%u ok=%d pc=%06X transfers=%u rings=%u zero_copy=%d node=%X control=%04X reason=%s\n",
            probe->frame_events, ok, state->pc, transfers, ring_transfers, zero_copied, timeline->node,
            timeline->words[1], state->reason);
    return ok;
}

/* Device lock is held by the APU caller. Exclude the known guest writers
 * until the frame's private DMA either validates or fails. */
static void thirdage_gp_live_frame(MCPXAPUState *d, float mixbins[32][32])
{
    TaGpLiveFrame *live = &ta_gp_live;
    if (!live->enabled || !ta_gp_command_vm || ta_gp_command_epoch != d->gp_mapping_epoch)
        return;
    uint64_t writer = ta_gp_writer_read(live->writers);
    if (!ta_gp_try_reserve(live->writers, writer)) return;
    uint32_t header[6];
    uint8_t *destination = d->ram_ptr + live->owner + 0x800;
    memcpy(header, destination, sizeof(header));
    if (live->waiting && header[4] == 0) {
        ta_gp_release(live->writers);
        return;
    }
    static const uint32_t update[] = {0x32, 0x4e0, 0x1c60, 0x84, 2, 0};
    TaGpLiveBacking *backing = calloc(1, sizeof(*backing));
    uint8_t *outputs[3];
    bool valid = backing && (!live->waiting || !memcmp(header, update, sizeof(update))) &&
                 thirdage_gp_live_backing(d, live, backing, outputs);
    DspExecSnapshot state = {0};
    bool published = false;
    if (valid) {
        backing->second = live->waiting;
        dsp_exec_snapshot(ta_gp_command_vm, &state);
        valid = thirdage_gp_live_execute(live, backing, mixbins, &state);
        if (valid && !backing->second) {
            memcpy(outputs[0], backing->data + 0x8000, 0x3000);
            memcpy(outputs[1], backing->data + 0xb000, 0xa00);
            memcpy(outputs[2], backing->data + 0xc000, 0x5d000);
            live->waiting = true;
        } else if (valid) {
            const uint8_t *result = backing->data + 0x800;
            uint32_t original_payload[0x84];
            memcpy(original_payload, destination + 0x1460, sizeof(original_payload));
            long completed;
            memcpy(&completed, result + 16, 4);
            valid = completed == 0 &&
                    !memcmp(result, header, 16) && !memcmp(result + 20, header + 5, 4) &&
                    !memcmp(destination, header, sizeof(header)) &&
                    !memcmp(original_payload, backing->data + 0x1c60, sizeof(original_payload));
            if (valid)
                published = _InterlockedCompareExchange(
                    (volatile long *)(destination + 16), completed, 2) == 2;
            valid = published;
            if (published) {
                ++live->updates;
                /* The probe's 4096-transfer guard bounds one transaction, not
                 * the lifetime of this audio mapping. Start the next budget
                 * only after validated DSP execution and atomic writeback.
                 * Preserve the VM, timeline and frame sequence across calls. */
                live->probe.dma.serviced = 0;
                live->waiting = false;
            }
            fprintf(stderr, "[GP-LIVE-UPDATE] slot=%08X published=%d update=%u\n",
                    live->owner + 0x810, published, live->updates);
        }
    }
    if (!valid) {
        live->enabled = false;
        fprintf(stderr, "[GP-LIVE] rejected frame or active binding; slot=%08X command=%u\n",
                live->owner + 0x810, header[4]);
    }
    free(backing);
    ta_gp_release(live->writers);
}
