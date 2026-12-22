#include <windows.h>
static struct {
    long long stamp;
    uint32_t seq,prev,delta,reset,published,scale,accum,groups;
    struct { long long ticks; uint32_t tris,large; } sw[256];
} observation;
static void observe_flip(void) {
    static FILE *fp;
    static unsigned seq;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if(!fp) {
        char path[1024]; LARGE_INTEGER hz;
        QueryPerformanceFrequency(&hz);
        snprintf(path,sizeof(path),"%s/frameclock.bin",forestOptions.TA_FOREST_DIR);
        fp=fopen(path,"wb");
        if(!fp) abort();
        fwrite(&hz,sizeof(hz),1,fp);
    }
    const uint8_t *base=(const uint8_t*)xbox_GetMemoryOffset();
    observation.stamp=now.QuadPart;
    observation.seq=++seq;
#ifdef TA_BATTLE_SPEED
    extern void forest_metrics(uint64_t*);
    static FILE *metrics;
    if(!metrics) {
        char path[1024];
        snprintf(path,sizeof(path),"%s/transfers-v2.bin",forestOptions.TA_FOREST_DIR);
        metrics=fopen(path,"wb");
        if(!metrics) abort();
    }
    uint64_t row[6]={now.QuadPart};
    forest_metrics(row+1);
    if(!fwrite(row,sizeof(row),1,metrics)) abort();
#endif
    memcpy(&observation.prev,base+0x2FD284,12);
    memcpy(&observation.published,base+0x30AF68,4);
    memcpy(&observation.scale,base+0x2F512C,4);
    memcpy(&observation.accum,base+0x2FD290,4);
    if(!fwrite(&observation,sizeof(observation),1,fp)) abort();
    memset(&observation,0,sizeof(observation));
}
