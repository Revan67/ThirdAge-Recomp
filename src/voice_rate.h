#pragma once
#include <math.h>

/* Each voice owns a fractional source interval across 32-frame mixer
 * blocks. Stretch by interpolation and compress by averaging all of the
 * input intervals covered by each output sample. */
typedef struct {
    double remaining;
    float prev[2], last[2];
    int primed;
} VoiceRate;

static int rate_block(VoiceRate *s, float dst[][2], int n, float ratio,
                      int (*pull)(void *, float (*)[2], int), void *ctx)
{
    if (!(ratio > 0)) return -1;
    double step = 1.0 / ratio;
    if (!(step > 0 && step <= 65536)) return -1;
    float buf[32][2];
    int pos = 0, count = 0;
    for (int i = 0; i < n; ++i) {
        double need = step, sum[2] = {0, 0};
        while (need > 0) {
            if (s->remaining == 0) {
                if (pos == count) {
                    /* Do not advance the guest cursor or notifier into the next block. */
                    double demand = need + (n - i - 1) * step;
                    int want = demand >= 32 ? 32 : (int)ceil(demand);
                    count = pull(ctx, buf, want);
                    if (count <= 0) return i;
                    pos = 0;
                }
                for (int k = 0; k < 2; ++k) {
                    s->prev[k] = s->primed ? s->last[k] : buf[pos][k];
                    s->last[k] = buf[pos][k];
                }
                ++pos;
                s->primed = 1;
                s->remaining = 1;
            }
            double w = need < s->remaining ? need : s->remaining;
            if (step > 1)
                for (int k = 0; k < 2; ++k) sum[k] += w * s->last[k];
            need -= w;
            s->remaining -= w;
        }
        for (int k = 0; k < 2; ++k)
            dst[i][k] = step > 1 ? (float)(sum[k] / step) :
                (float)(s->last[k] + s->remaining * ((double)s->prev[k] - s->last[k]));
    }
    return n;
}
