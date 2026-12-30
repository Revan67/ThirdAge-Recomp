#pragma once
#include <math.h>

/* Dry 48 kHz stereo monitor. Keep all guest sends intact for the GP.
 * Only front, center and rear speaker feeds belong in this downmix. */
typedef struct { float attenuation; } TA_Stereo;
static void ta_stereo_pair(TA_Stereo *state, const float *bins, int stride,
                           float dry[2], float output[2])
{
    const float root_half = 0.7071067812f;
    float center = bins[2 * stride] * root_half;
    for (int ch = 0; ch < 2; ++ch)
        dry[ch] = root_half * (bins[ch * stride] + center + root_half * bins[(4 + ch) * stride]);

    /* Apply the same gain to both channels. Instant attack, 80 ms recovery. */
    float peak = fmaxf(fabsf(dry[0]), fabsf(dry[1]));
    float reduction = peak > 0.98f ? 1.0f - 0.98f / peak : 0.0f;
    state->attenuation = fmaxf(reduction, state->attenuation * 0.9997396172f);
    for (int ch = 0; ch < 2; ++ch) output[ch] = dry[ch] * (1.0f - state->attenuation);
}
