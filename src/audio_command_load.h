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
