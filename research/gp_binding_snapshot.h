/* Research overlay only. Included after apu_dsp.c definitions.
 * The device lock covers runtime reset/register writes, not guest RAM stores.
 */
#include "apu_dsp_dma_probe.h"
#include "apu_dsp_physical_map.h"

static TaAudioResource ta_gp_private_image;
static uint8_t *ta_gp_private_pool;
static uint64_t ta_gp_private_epoch;
static bool ta_gp_private_reported;
static DspExec *ta_gp_command_vm;
static uint64_t ta_gp_command_epoch;
static bool ta_gp_command_reported;

typedef struct {
    DspExec *vm;
    const uint8_t *request, *pram, *result;
    uint64_t epoch;
    bool publish, published;
    DspOfflineProbe probe;
    DspDmaTimeline timeline;
} TaGpCommandReplay;

#include "../../../research/gp_command_live_frame.h"

static uint8_t *thirdage_gp_resolve_pool(void *opaque, uint32_t physical,
                                         size_t length, bool write)
{
    return mcpx_dsp_physical_lookup(opaque, 2, physical, length, write);
}

static void thirdage_gp_probe_effect_frame(DspExec *vm, DspExecSnapshot *state)
{
    uint32_t table[105][2] = {0};
    for (unsigned page = 12; page < 105; ++page)
        table[page][0] = page * 4096;
    McpxDspPhysicalBinding bindings[] = {
        {0x1000, (uint8_t *)table, sizeof(table), false},
        {0xc000, ta_gp_private_pool, 0x5d000, true},
    };
    McpxDspDmaProbe dma = {
        .vm = vm, .gp = true, .effects_msb = true, .table = 0x1000,
        .max_sge = 104, .resolve = thirdage_gp_resolve_pool, .opaque = bindings,
    };
    bool ok = dsp_exec_set_peripherals(vm, mcpx_dsp_dma_probe_read,
                                       mcpx_dsp_dma_probe_write, &dma);
    for (unsigned steps = 0; ok && state->pc != 0x650 && steps < 12000; ++steps) {
        const uint32_t pc = state->pc;
        ok = dsp_exec_step(vm);
        dsp_exec_snapshot(vm, state);
        /* Match the existing isolated replay: service after START is observed. */
        if (ok && pc == 0x63a && state->pc != pc && dma.running) {
            while (ok && dma.running && dma.serviced < 45)
                ok = mcpx_dsp_dma_probe_service(&dma);
            ok = ok && !dma.running && (dma.status & 0x80);
        }
    }
    uint32_t checksum = 2166136261u;
    for (unsigned i = 0; i < 0x5d000; ++i)
        checksum = (checksum ^ ta_gp_private_pool[i]) * 16777619u;
    ok = ok && state->pc == 0x650 && !state->faulted && dma.serviced == 45;
    fprintf(stderr, "[GP-EFFECT-FRAME] ok=%d pc=%06X descriptors=%u checksum=%08X reason=%s\n",
            ok, state->pc, dma.serviced, checksum, state->reason);
}

/* Diagnostic JSR into the captured effects image. No peripheral handlers:
 * any I/O before the selected stop is an interpreter fault. */
static void thirdage_gp_probe_effect_init(MCPXAPUState *d)
{
    DspExec *vm = dsp_exec_create(true);
    const TaAudioResource *image = &ta_gp_private_image;
    DspExecSnapshot state = {0};
    uint32_t flags = 0, coefficient = 0, cursor = 0;
    bool ok = vm && image->program_words == 0x4e0 &&
        dsp_exec_write(vm, 2, 0, d->gp.dsp->core.pram[0]) &&
        dsp_exec_write(vm, 2, 1, 0x195);
    for (unsigned i = 0; ok && i < image->program_words; ++i)
        ok = dsp_exec_write(vm, 2, 0x171 + i, image->program[0x171 + i]);
    for (unsigned i = 0; ok && i < 0x1000; ++i)
        ok = dsp_exec_write(vm, 0, i, image->x[i]);
    for (unsigned i = 0; ok && state.pc != 0x51b && i < 1000; ++i) {
        ok = dsp_exec_step(vm);
        dsp_exec_snapshot(vm, &state);
    }
    ok = ok && state.pc == 0x51b && !state.faulted &&
        dsp_exec_read(vm, 0, 0xb2, &flags) && flags == 3 &&
        dsp_exec_read(vm, 0, 0x161, &coefficient) && coefficient == 0x424778 &&
        dsp_exec_read(vm, 0, 0xd8, &cursor) && cursor == image->x[0xae];
    fprintf(stderr, "[GP-INIT] slot=%08X ok=%d pc=%06X instructions=%llu flags=%06X coefficient=%06X cursor=%06X reason=%s\n",
            image->owner, ok, state.pc, (unsigned long long)state.instructions,
            flags, coefficient, cursor, state.reason);
    if (ok && ta_gp_private_pool) thirdage_gp_probe_effect_frame(vm, &state);
    if (vm) dsp_exec_destroy(vm);
}

/* Called under the device lock by the diagnostic frame path. */
static void thirdage_gp_report_private_image(MCPXAPUState *d, float mixbins[32][32])
{
    if (ta_gp_command_vm && ta_gp_command_epoch != d->gp_mapping_epoch) {
        dsp_exec_destroy(ta_gp_command_vm);
        ta_gp_command_vm = NULL;
        ta_gp_live.enabled = false;
    }
    if (ta_gp_command_vm && !ta_gp_command_reported) {
        DspExecSnapshot state = {0};
        dsp_exec_snapshot(ta_gp_command_vm, &state);
        fprintf(stderr, "[GP-COMMAND-RETAINED] pc=%06X epoch=%llu\n", state.pc,
                (unsigned long long)ta_gp_command_epoch);
        ta_gp_command_reported = true;
    }
    thirdage_gp_live_frame(d, mixbins);
    if (!ta_gp_private_image.loaded) return;
    if (ta_gp_private_epoch != d->gp_mapping_epoch) {
        ta_gp_private_image.loaded = 0;
        free(ta_gp_private_pool);
        ta_gp_private_pool = NULL;
        return;
    }
    if (!ta_gp_private_reported) {
        ta_gp_private_reported = true;
        fprintf(stderr, "[GP-INSTALLED] slot=%08X epoch=%llu P171=%06X X80=%06X\n",
                ta_gp_private_image.owner, (unsigned long long)ta_gp_private_epoch,
                ta_gp_private_image.program[0x171], ta_gp_private_image.x[0x80]);
        if (getenv("THIRDAGE_GP_EXEC_INIT"))
            thirdage_gp_probe_effect_init(d);
        free(ta_gp_private_pool);
        ta_gp_private_pool = NULL;
    }
}

static bool thirdage_gp_lock_snapshot_impl(MCPXAPUState *d, uint32_t table,
                              uint32_t limit, uint32_t owner,
                              uint32_t physical, uint8_t *bytes,
                              uint32_t ring_physical, uint8_t *paired, uint64_t *epoch,
                              volatile long long *writers, uint64_t expected,
                              const TaAudioResource *staged,
                              const uint8_t *prepared_bytes,
                              uint64_t prepared_epoch, uint32_t table_va,
                              TaGpCommandReplay *replay)
{
    if (!d || !bytes || !epoch || !d->ram_ptr || owner < 0x80000000u ||
        (uint64_t)owner + 0x3578 > UINT64_C(0x84000000) ||
        limit < 3 || limit >= 524 || (staged && (!writers || !prepared_bytes || paired)))
        return false;

    uint8_t *pool = NULL;
    const char *pool_path = staged ? getenv("THIRDAGE_GP_EFFECT_POOL") : NULL;
    if (pool_path && *pool_path) {
        FILE *file = fopen(pool_path, "rb");
        if (!file) return false;
        pool = malloc(0x5d000);
        bool complete = pool && fread(pool, 1, 0x5d000, file) == 0x5d000 &&
                        fgetc(file) == EOF && !ferror(file);
        if (fclose(file) || !complete) {
            free(pool);
            return false;
        }
    }
    const bool compact_capture = paired && !ring_physical;
    const char *result_path = !replay && compact_capture ? getenv("THIRDAGE_GP_COMMAND_RESULT") : NULL;
    uint8_t result[0x4d90];
    bool result_read = false;
    if (result_path && *result_path) {
        FILE *file = fopen(result_path, "rb");
        if (file) {
            result_read = fread(result, 1, sizeof(result), file) == sizeof(result) &&
                          fgetc(file) == EOF && !ferror(file);
            if (fclose(file)) result_read = false;
        }
    }
    qemu_mutex_lock(&d->lock);
    const bool reserved = writers && ta_gp_try_reserve(writers, expected);
    bool valid = (!writers || reserved) && d->gp.dsp && d->gp.dsp->bootstrap_loaded &&
                 d->regs[NV_PAPU_GPSADDR] == table &&
                 d->regs[NV_PAPU_GPSMAXSGE] == limit;
    uint8_t *entries = valid ? dsp_resolve(d, table, 32, false) : NULL;
    uint8_t *source = valid ? dsp_resolve(d, physical + 0x800, 0x2d78, false) : NULL;
    valid = entries && source == d->ram_ptr + owner + 0x800;
    if (valid) {
        for (unsigned i = 0; i < 4; ++i) {
            uint32_t entry[2];
            memcpy(entry, entries + 8 * i, sizeof(entry));
            if (entry[0] != physical + 4096 * i || entry[1]) {
                valid = false;
                break;
            }
        }
    }
    if (valid && reserved) {
        /* The four validated SGEs and pointer identity prove contiguity. */
        memcpy(bytes, source, 0x2d78);
    } else if (valid)
        valid = mcpx_dsp_sg_transfer(dsp_resolve, d, table, limit,
                                     0x800, bytes, 0x2d78, false);
    if (valid && paired && ring_physical) {
        const uint8_t *ring_entries = limit >= 10 ?
            dsp_resolve(d, table + 8 * 8, 3 * 8, false) : NULL;
        valid = ring_entries != NULL;
        for (unsigned i = 0; valid && i < 3; ++i) {
            uint32_t entry[2];
            memcpy(entry, ring_entries + 8 * i, sizeof(entry));
            valid = entry[0] == ring_physical + 4096 * i && entry[1] == 0;
        }
        if (valid)
            valid = mcpx_dsp_sg_transfer(dsp_resolve, d, table, limit,
                                         0x8000, paired + 0x2000, 0x3000, false);
    }
    if (valid && (compact_capture || staged)) {
        const uint32_t expected_records[] = {
            owner, physical, 0xc000, 1, table_va, table, 0x1060, 0,
        };
        /* Fixed original guest records, checked inside the writer reservation. */
        valid = reserved &&
                !memcmp(d->ram_ptr + 0x225428, expected_records, sizeof(expected_records));
    }
    if (valid && paired)
        memcpy(paired, d->gp.dsp->core.pram, 0x2000);
    if (valid) *epoch = d->gp_mapping_epoch;
    if (valid && staged) {
        valid = prepared_epoch == *epoch &&
                staged->loaded && staged->owner == owner + 0x810 &&
                !memcmp(bytes, prepared_bytes, 0x2d78);
        if (valid) {
            ta_gp_private_image = *staged;
            ta_gp_private_epoch = *epoch;
            ta_gp_private_reported = false;
            uint8_t *previous = ta_gp_private_pool;
            ta_gp_private_pool = pool;
            pool = previous;
        }
    }
    const bool result_matches = result_read && valid && reserved &&
        ta_audio_gp_load_can_publish(bytes, result, 0x2d78, result + 0x4d78) &&
        !memcmp(paired, result + 0x2d78, 0x2000);
    if (replay && valid) {
        valid = reserved && *epoch == replay->epoch &&
                !memcmp(paired, replay->pram, 0x2000) &&
                ta_audio_gp_load_can_publish(bytes, replay->request, 0x2d78, replay->result);
        uint8_t *destination = valid && replay->publish ?
            dsp_resolve(d, physical + 0x810, 4, true) : NULL;
        if (valid && replay->publish)
            valid = destination == source + 16 && !((uintptr_t)destination & 3);
        if (valid) {
            DspExec *previous = ta_gp_command_vm;
            ta_gp_command_vm = replay->vm;
            if (replay->publish) {
                long pending, completed;
                memcpy(&pending, replay->request + 16, sizeof(pending));
                memcpy(&completed, replay->result + 16, sizeof(completed));
                replay->published = _InterlockedCompareExchange(
                    (volatile long *)destination, completed, pending) == pending;
                valid = replay->published;
            }
            if (valid) {
                replay->vm = previous;
                ta_gp_command_epoch = *epoch;
                ta_gp_command_reported = false;
                const char *live = getenv("THIRDAGE_GP_LIVE_UPDATE");
                const char *limit_env = getenv("THIRDAGE_GP_LIVE_UPDATES");
                ta_gp_live = (TaGpLiveFrame){
                    .enabled = replay->published && live && !strcmp(live, "1"),
                    .max_updates = limit_env && !strcmp(limit_env, "3") ? 3 :
                                   limit_env && !strcmp(limit_env, "2") ? 2 : 1,
                    .owner = owner, .scratch = physical, .table = table, .table_va = table_va,
                    .limit = limit, .writers = writers,
                    .probe = replay->probe, .timeline = replay->timeline,
                };
            } else {
                ta_gp_command_vm = previous;
            }
        }
    }
    if (reserved) ta_gp_release(writers);
    qemu_mutex_unlock(&d->lock);
    free(pool);
    if (valid && !replay && compact_capture && getenv("THIRDAGE_GP_COMMAND_EXEC")) {
        uint8_t command_result[24], current[0x2d78], current_pram[0x2000];
        uint64_t current_epoch = 0;
        const char *mute = getenv("RECOMP_AUDIO_MUTE");
        const char *publish = getenv("THIRDAGE_GP_COMMAND_PUBLISH");
        TaGpCommandReplay command = {
            .request = bytes, .pram = paired, .result = command_result, .epoch = *epoch,
            .publish = mute && !strcmp(mute, "1") && publish && !strcmp(publish, "1"),
        };
        command.vm = thirdage_gp_replay_command(bytes, paired, command_result,
                                                &command.probe, &command.timeline);
        const bool executed = command.vm != NULL;
        const bool matched = executed &&
            thirdage_gp_lock_snapshot_impl(d, table, limit, owner, physical, current, 0,
                current_pram, &current_epoch, writers, expected, NULL, NULL, 0, table_va, &command);
        if (command.vm) dsp_exec_destroy(command.vm);
        fprintf(stderr, "[GP-COMMAND-REVALIDATE] slot=%08X executed=%d matched=%d published=%d\n",
                owner + 0x810, executed, matched, command.published);
    }
    if (result_path && *result_path)
        fprintf(stderr, "[GP-RESULT-CHECK] slot=%08X read=%d matched=%d\n",
                owner + 0x810, result_read, result_matches);
    return valid;
}


bool thirdage_gp_lock_snapshot(MCPXAPUState *d, uint32_t table,
                              uint32_t limit, uint32_t owner,
                              uint32_t physical, uint8_t *bytes,
                              uint32_t ring_physical, uint8_t *paired, uint64_t *epoch,
                              volatile long long *writers, uint64_t expected,
                              const TaAudioResource *staged,
                              const uint8_t *prepared_bytes,
                              uint64_t prepared_epoch, uint32_t table_va)
{
    return thirdage_gp_lock_snapshot_impl(d, table, limit, owner, physical, bytes,
        ring_physical, paired, epoch, writers, expected, staged, prepared_bytes,
        prepared_epoch, table_va, NULL);
}
