// Private diagnostic. Bound both guest entries and processed FE methods.
static INIT_ONCE callsOnce=INIT_ONCE_STATIC_INIT;
static FILE *callsFile;
static volatile LONG callsCount;
static BOOL CALLBACK calls_open(PINIT_ONCE once,PVOID param,PVOID *context){
    const char *path=getenv("TA_SOUND_CALLS");
    if(path && *path) callsFile=fopen(path,"wbx");
    if(callsFile) setvbuf(callsFile,NULL,_IOFBF,262144);
    return TRUE;
}
void ta_sound_call(unsigned address,unsigned ret,unsigned arg,unsigned next){
    InitOnceExecuteOnce(&callsOnce,calls_open,NULL,NULL);
    if(!callsFile) return;
    LONG n=InterlockedIncrement(&callsCount);
    if(n>12000000) return;
    LARGE_INTEGER now;
    QueryPerformanceCounter(&now);
    struct { long long t; unsigned tid,address,ret,arg,next,pad; } item={
        now.QuadPart,GetCurrentThreadId(),address,ret,arg,next,0};
    fwrite(&item,sizeof(item),1,callsFile);
    if(!(n&8191)) fflush(callsFile);
}
