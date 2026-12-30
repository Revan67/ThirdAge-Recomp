#pragma once
/* Pull through the title's normal decoder, stream, loop and notification paths. */
typedef struct { MCPXAPUState *d; uint16_t v; } VoicePull;

static int vp_pull(void *ctx, float src[][2], int n)
{
    VoicePull *p = (VoicePull *)ctx;
    if (!voice_get_mask(p->d, p->v, NV_PAVS_VOICE_PAR_STATE,
                        NV_PAVS_VOICE_PAR_STATE_ACTIVE_VOICE)) return 0;
    memset(src, 0, n * sizeof(*src));
    return voice_get_samples(p->d, p->v, src, n);
}

static int voice_resample(MCPXAPUState *d, uint16_t v, float samples[][2],
                          int n, float rate)
{
    VoicePull p = {d, v};
    return rate_block(&voice_rates[v], samples, n, rate, vp_pull, &p);
}
