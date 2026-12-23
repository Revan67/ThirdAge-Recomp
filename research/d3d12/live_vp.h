#pragma once
#include <stdint.h>
// Records refer only to the current synchronous submission, in draw order.
typedef struct { unsigned base, first, count, fixed; } LiveRange;
typedef struct {
    float data[524288][4];
    uint16_t indices[524288];
    LiveRange ranges[2048];
#ifdef TA_CHECK_VP
    float rawPosition[524288][4];
#endif
    unsigned used, indexCount, draws;
} LiveVP;
#ifdef __cplusplus
extern "C" {
#endif
extern LiveVP liveStream;
extern const unsigned *liveSlots;
extern unsigned liveFlip;
#ifdef __cplusplus
}
#endif
