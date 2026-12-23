// Poll-thread wall time. Flush includes GPU waiting. Triangle loops include
// software raster work measured separately by the existing frame clock.
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
enum { GEO_OTHER, GEO_SETUP, GEO_COLLECT, GEO_PROGRAM, GEO_FIXED, GEO_FLUSH, GEO_COUNT };
static struct {
    long long ticks[GEO_COUNT];
    unsigned calls[GEO_COUNT],tris,programTris,prepared;
} geometry;
static unsigned geometry_stage(unsigned next) {
    static LARGE_INTEGER last;
    static unsigned current;
    unsigned prior=current;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    if(last.QuadPart) geometry.ticks[current]+=now.QuadPart-last.QuadPart;
    ++geometry.calls[next];
    current=next;
    last=now;
    return prior;
}
// Indices are guest uint16_t values. Never reuse observations across batches.
static unsigned geometry_seen[65536], geometry_epoch;
static unsigned fixedTris,uniqueIndices,degenerate,clippedAway,clipCalls;
static void geometry_fixed(unsigned a,unsigned b,unsigned c) {
    ++fixedTris;
    degenerate+=(a==b || a==c || b==c);
    const unsigned indices[]={a,b,c};
    for(unsigned i=0;i<3;i++) {
        unsigned key=indices[i];
        if(geometry_seen[key]!=geometry_epoch) {
            geometry_seen[key]=geometry_epoch;
            ++uniqueIndices;
        }
    }
}
static void geometry_report(unsigned flip) {
    static FILE *fp;
    if(!fp) {
        char path[1024];
        snprintf(path,sizeof(path),"%s/geometry.csv",forestOptions.TA_FOREST_DIR);
        fp=fopen(path,"wb");
        if(!fp) abort();
        fprintf(fp,"flip,other,setup,collect,program,fixed,flush,batches,groups,tris,programTris,prepared,fixedProjective,uniqueIndices,degenerate,clipCalls,clippedAway\n");
    }
    geometry_stage(GEO_OTHER);
    fprintf(fp,"%u",flip);
    for(unsigned i=0;i<GEO_COUNT;i++) fprintf(fp,",%lld",geometry.ticks[i]);
    fprintf(fp,",%u,%u,%u,%u,%u,%u,%u,%u,%u,%u\n",geometry.calls[GEO_COLLECT],geometry.calls[GEO_FLUSH],
        geometry.tris,geometry.programTris,geometry.prepared,
        fixedTris,uniqueIndices,degenerate,clipCalls,clippedAway);
    fixedTris=uniqueIndices=degenerate=clipCalls=clippedAway=0;
    if(!(flip%64)) fflush(fp);
    memset(&geometry,0,sizeof(geometry));
}
