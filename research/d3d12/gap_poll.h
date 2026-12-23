// Diagnostic poll thread only. Exclude time inside nv2a_pb_consume.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
static LARGE_INTEGER gap_first, gap_last, gap_rate;
static long long gap_longest;
static unsigned gap_empty;
static void gap_reset(void) {
    QueryPerformanceCounter(&gap_first);
    gap_last=gap_first;
    gap_longest=0;
    gap_empty=0;
}
static void gap_poll(uint32_t get,uint32_t put) {
    if(!gap_rate.QuadPart) {
        QueryPerformanceFrequency(&gap_rate);
        gap_reset();
    }
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    long long span=now.QuadPart-gap_last.QuadPart;
    if(span>gap_longest) gap_longest=span;
    gap_last=now;
    if(get==put) { ++gap_empty; return; }
    long long elapsed=now.QuadPart-gap_first.QuadPart;
    if(elapsed>gap_rate.QuadPart/50)
        fprintf(stderr,"[poll-gap] qpc=%lld ticks=%lld longest=%lld empty=%u\n",
            now.QuadPart,elapsed,gap_longest,gap_empty);
}
