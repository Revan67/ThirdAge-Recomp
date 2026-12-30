/* Offline portable audio checks. No audio device and no game process. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "voice_rate.h"
#include "voice_stereo.h"

enum { NV_PAVS_VOICE_PAR_STATE, NV_PAVS_VOICE_PAR_STATE_ACTIVE_VOICE };
typedef struct {
    int position, limit, chunk;
} MCPXAPUState;
static VoiceRate voice_rates[2];

static int voice_get_mask(MCPXAPUState *s, unsigned v, int key, int field)
{
    assert(v < 2 && key == NV_PAVS_VOICE_PAR_STATE && field == NV_PAVS_VOICE_PAR_STATE_ACTIVE_VOICE);
    return s->position < s->limit;
}

static int voice_get_samples(MCPXAPUState *s, unsigned v, float out[][2], int n)
{
    assert(n >= 1 && n <= 32);
    if (n > s->chunk) n = s->chunk;
    if (n > s->limit - s->position) n = s->limit - s->position;
    for (int i = 0; i < n; ++i) {
        float x = (float)(++s->position + 100 * v);
        out[i][0] = x;
        out[i][1] = -x;
    }
    return n;
}

#include "voice_pull.h"

static void test_rate(void)
{
    static float full[4096][2], blocks[4096][2];
    const float rates[] = {1, 2, 0.5f, 0.8f, exp2f(2972.f/4096), exp2f(3185.f/4096)};
    const int chunks[] = {1, 17, 32};
    for (int k = 0; k < 6; ++k) {
        MCPXAPUState stream = {0, 8300, 11};
        memset(voice_rates, 0, sizeof voice_rates);
        assert(voice_resample(&stream, 0, full, 4096, rates[k]) == 4096);
        int consumed = stream.position;
        assert(consumed == (int)ceil(4096.0/rates[k]));
        for (int i = 0; i < 4096; ++i) {
            assert(full[i][1] == -full[i][0]);
            if (rates[k] == 1) assert(full[i][0] == i + 1);
            if (rates[k] == 2) assert(full[i][0] == (i ? (i+1)*0.5f : 1));
            if (rates[k] == 0.5f) assert(full[i][0] == 2*i + 1.5f);
        }
        for (int b = 0; b < 3; ++b) {
            stream.position = 0;
            memset(voice_rates, 0, sizeof voice_rates);
            for (int i = 0; i < 4096; i += chunks[b]) {
                int n = 4096 - i;
                if (n > chunks[b]) n = chunks[b];
                assert(voice_resample(&stream, 0, blocks+i, n, rates[k]) == n);
            }
            assert(stream.position == consumed && !memcmp(full,blocks,sizeof full));
        }
    }
    MCPXAPUState a = {0,17,5}, b = {0,20,11};
    memset(voice_rates, 0, sizeof voice_rates);
    assert(voice_resample(&a,0,full,7,2) == 7 && a.position == 4);
    assert(voice_resample(&b,1,full,5,1) == 5 && full[0][0] == 101);
    assert(voice_resample(&a,0,full,11,1) == 11 && full[0][0] == 4.5f);
    memset(&voice_rates[0], 0, sizeof voice_rates[0]);
    assert(voice_resample(&a,0,full,32,2) == 4 && full[0][0] == 16 && full[3][0] == 17);
    assert(voice_resample(&a,0,full,32,2) == 0);
    assert(voice_resample(&b,1,full,32,NAN) < 0 && b.position == 5);
    puts("PASS six rates, block boundaries, partial pulls, final samples, independent voices and reset");
}

static void test_stereo(void)
{
    const float gains[6][2] = {{.70710678f,0},{0,.70710678f},{.5f,.5f},{0,0},{.5f,0},{0,.5f}};
    TA_Stereo state = {0};
    float dry[2], out[2];
    for (int i = 0; i < 32; ++i) {
        float bins[32] = {0};
        bins[i] = 1;
        ta_stereo_pair(&state,bins,1,dry,out);
        for (int j = 0; j < 2; ++j) {
            assert(fabsf(out[j] - (i < 6 ? gains[i][j] : 0)) < 1e-6f);
            assert(out[j] == dry[j]);
        }
    }
    float peak[6] = {4,-1,0,0,0,0}, quiet[6] = {0};
    ta_stereo_pair(&state,peak,1,dry,out);
    assert(fabsf(out[0]-.98f)<1e-6f && fabsf(out[1]+.245f)<1e-6f);
    float initial = state.attenuation;
    for (int i = 0; i < 3840; ++i) ta_stereo_pair(&state,quiet,1,dry,out);
    assert(fabsf(state.attenuation / initial - expf(-1)) < .0001f);
    puts("PASS 32 routes, linked peak limiting, channel ratio and 80 ms recovery");
}

int main(void)
{
    test_rate();
    test_stereo();
    return 0;
}
