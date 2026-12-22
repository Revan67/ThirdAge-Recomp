/* The caller holds the GP mapping stable throughout command staging. */
#pragma once
#include "audio_resource_model.h"
#include "apu_dsp_sg.h"

static inline enum TaAudioResult ta_audio_stage_gp_load(
    TaAudioResource *state, uint64_t generation, uint32_t owner,
    McpxDspResolve resolve, void *backing, uint32_t table, uint32_t max_sge)
{
    unsigned char header[24];
    uint32_t words[6];
    if (!state || !state->generation || !state->owner)
        return TA_AUDIO_INVALID;
    if (generation != state->generation || owner != state->owner)
        return TA_AUDIO_STALE;
    if (!mcpx_dsp_sg_transfer(resolve, backing, table, max_sge, 0x800,
                             header, sizeof(header), false))
        return TA_AUDIO_INVALID;
    for (unsigned i = 0; i < 6; ++i) {
        const unsigned char *word = header + i * 4;
        words[i] = ta_audio_word(word) | ((uint32_t)word[3] << 24);
    }
    if (words[4] != 3 || words[5])
        return TA_AUDIO_UNSUPPORTED;
    if (words[0] || !words[1] || words[1] > 0x800 - 0x171 ||
        !words[3] || words[3] > 0xf80 || words[2] % 4)
        return TA_AUDIO_INVALID;

    unsigned char program[(0x800 - 0x171) * 4], resource[0xf80 * 4];
    const size_t program_size = words[1] * 4, resource_size = words[3] * 4;
    if (!mcpx_dsp_sg_transfer(resolve, backing, table, max_sge, 0x818,
                             program, program_size, false) ||
        !mcpx_dsp_sg_transfer(resolve, backing, table, max_sge, words[2],
                             resource, resource_size, false))
        return TA_AUDIO_INVALID;
    return ta_audio_stage(state, generation, owner, words, program, program_size,
                          resource, resource_size);
}

#include "audio_command_writeback.h"

/* Used only by the private publication model. */
static inline bool ta_audio_gp_load_publish_private(
    uint8_t *current, const uint8_t *request, size_t length, const uint8_t result[24])
{
    if (!ta_audio_gp_load_can_publish(current, request, length, result))
        return false;
    memcpy(current + 16, result + 16, 4);
    return true;
}

/* Isolated contiguous scratch profile. The caller serializes mapping changes
 * and holds allocation lifetimes across this call. IDs must change on reuse.
 * This stages host state only and never publishes guest completion. */
typedef struct {
    uint64_t generation, table_allocation, scratch_allocation;
    uint32_t owner, table, scratch, scratch_size, max_sge;
} TaAudioGpBinding;

typedef struct {
    const TaAudioGpBinding *binding;
    McpxDspResolve resolve;
    void *backing;
} TaAudioGpBoundResolver;

static inline uint8_t *ta_audio_resolve_bound_gp(
    void *opaque, uint32_t physical, size_t length, bool write)
{
    TaAudioGpBoundResolver *bound = opaque;
    const TaAudioGpBinding *b = bound->binding;
    const uint64_t end = (uint64_t)physical + length;
    if (write)
        return NULL;
    if (physical >= b->scratch && end <= (uint64_t)b->scratch + b->scratch_size)
        return bound->resolve(bound->backing, physical, length, false);
    if (physical < b->table || length != 8 || (physical - b->table) % 8)
        return NULL;
    const uint32_t index = (physical - b->table) / 8;
    if (index > b->max_sge || index >= b->scratch_size / 4096)
        return NULL;
    uint8_t *entry = bound->resolve(bound->backing, physical, length, false);
    const uint32_t expected = b->scratch + index * 4096;
    if (!entry || ta_audio_word(entry) + ((uint32_t)entry[3] << 24) != expected ||
        entry[4] || entry[5] || entry[6] || entry[7])
        return NULL;
    return entry;
}

static inline enum TaAudioResult ta_audio_stage_bound_gp_load(
    TaAudioResource *state, const TaAudioGpBinding *request,
    const TaAudioGpBinding *active, McpxDspResolve resolve, void *backing)
{
    if (!request || !active || !resolve || !active->table_allocation ||
        !active->scratch_allocation || active->scratch % 4096 ||
        !active->scratch_size || active->scratch_size % 4096)
        return TA_AUDIO_INVALID;
    if (request->generation != active->generation ||
        request->owner != active->owner ||
        request->table_allocation != active->table_allocation ||
        request->scratch_allocation != active->scratch_allocation ||
        request->table != active->table || request->scratch != active->scratch ||
        request->scratch_size != active->scratch_size || request->max_sge != active->max_sge)
        return TA_AUDIO_STALE;
    const uint64_t table_end = (uint64_t)active->table + ((uint64_t)active->max_sge + 1) * 8;
    const uint64_t scratch_end = (uint64_t)active->scratch + active->scratch_size;
    if (table_end > UINT64_C(0x100000000) || scratch_end > UINT64_C(0x100000000) ||
        (active->table < scratch_end && active->scratch < table_end))
        return TA_AUDIO_INVALID;
    TaAudioGpBoundResolver bound = {active, resolve, backing};
    return ta_audio_stage_gp_load(state, active->generation, active->owner,
                                  ta_audio_resolve_bound_gp, &bound,
                                  active->table, active->max_sge);
}

/* A private staged image and the binding under which it was read.
 * Prepare and install each require caller-held backing lifetime and
 * serialization. The generation identifies one load transaction.
 * Neither operation writes a guest command or runs effects. */
typedef struct {
    TaAudioGpBinding binding;
    TaAudioResource image;
} TaAudioGpPreparedLoad;

static inline enum TaAudioResult ta_audio_prepare_bound_gp_load(
    TaAudioGpPreparedLoad *prepared, const TaAudioGpBinding *request,
    const TaAudioGpBinding *active, McpxDspResolve resolve, void *backing)
{
    TaAudioResource candidate = {0};
    if (!prepared || !request ||
        !ta_audio_new_session(&candidate, request->generation, request->owner))
        return TA_AUDIO_INVALID;
    enum TaAudioResult result =
        ta_audio_stage_bound_gp_load(&candidate, request, active, resolve, backing);
    if (result == TA_AUDIO_STAGED) {
        prepared->binding = *request;
        prepared->image = candidate;
    }
    return result;
}

static inline enum TaAudioResult ta_audio_install_bound_gp_load(
    TaAudioResource *installed, const TaAudioGpPreparedLoad *prepared,
    const TaAudioGpBinding *active, McpxDspResolve resolve, void *backing)
{
    if (!installed || !prepared || !prepared->image.loaded)
        return TA_AUDIO_INVALID;
    if (installed->generation >= prepared->binding.generation)
        return TA_AUDIO_STALE;
    TaAudioResource current = {0};
    if (!ta_audio_new_session(&current, prepared->binding.generation,
                              prepared->binding.owner))
        return TA_AUDIO_INVALID;
    enum TaAudioResult result =
        ta_audio_stage_bound_gp_load(&current, &prepared->binding, active, resolve, backing);
    if (result != TA_AUDIO_STAGED)
        return result;
    /* Check the current command and all accessed descriptors through staging,
     * then compare the independently decoded program and resource images. */
    if (current.program_words != prepared->image.program_words ||
        memcmp(current.program, prepared->image.program, sizeof(current.program)) ||
        memcmp(current.x, prepared->image.x, sizeof(current.x)))
        return TA_AUDIO_STALE;
    *installed = current;
    return TA_AUDIO_STAGED;
}
