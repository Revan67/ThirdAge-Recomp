// One row per nonempty collector flush. Flip numbers refer to the next flip.
static void joint_flush(const char *site,unsigned line) {
    if(!forest.batches) { forest_flush(); return; }
    static FILE *log;
    if(!log) {
        char path[1024];
        snprintf(path,sizeof(path),"%s/flush.csv",forestOptions.TA_FOREST_DIR);
        log=fopen(path,"wb");
        if(!log) abort();
        fprintf(log,"flip,site,line,batches,vertices,submits,stage,fence,unpack,total\n");
    }
    extern void forest_metrics(uint64_t*);
    uint64_t a[5],b[5];
    LARGE_INTEGER start,end;
    unsigned batches=forest.batches,vertices=forest.draw.vertex_count;
    forest_metrics(a);
    QueryPerformanceCounter(&start);
    forest_flush();
    QueryPerformanceCounter(&end);
    forest_metrics(b);
    fprintf(log,"%u,%s,%u,%u,%u,%llu,%llu,%llu,%llu,%lld\n",forest.flips+1,
        site,line,batches,vertices,b[0]-a[0],b[1]-a[1],b[2]-a[2],b[3]-a[3],
        end.QuadPart-start.QuadPart);
}
