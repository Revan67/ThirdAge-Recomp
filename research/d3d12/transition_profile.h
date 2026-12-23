static unsigned materialCalls;
static uint64_t equalBytes;
static long long sampledTicks;
static int profile_material(const void* a,const void* b,size_t n){
    LARGE_INTEGER begin,end;
    int sample=(++materialCalls%31)==1;
    if(sample) QueryPerformanceCounter(&begin);
    int different=memcmp(a,b,n);
    if(sample){
        QueryPerformanceCounter(&end);
        sampledTicks+=end.QuadPart-begin.QuadPart;
    }
    if(!different) equalBytes+=n;
    return different;
}
static void transition_report(unsigned flip){
    if(materialCalls) fprintf(stderr,"[material] %u %u %llu %lld\n",flip,materialCalls,equalBytes,sampledTicks);
    materialCalls=equalBytes=sampledTicks=0;
}
