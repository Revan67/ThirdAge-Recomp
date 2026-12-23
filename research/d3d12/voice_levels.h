// Diagnostic only. One sampled block per eight VP blocks, capped at 512 MiB.
static FILE *levelFile;
static unsigned levelIndex, levelBytes, levelActive, levelPaused;
static LARGE_INTEGER levelTime;
static int levelSample;
static void level_begin(void){
    if(!levelIndex){
        const char *p=getenv("TA_VOICE_LEVELS");
        if(p && *p) levelFile=fopen(p,"wbx");
        if(levelFile) setvbuf(levelFile,NULL,_IOFBF,262144);
    }
    levelSample=levelFile && !(levelIndex++ & 7);
    if(levelSample){
        QueryPerformanceCounter(&levelTime);
        levelActive=levelPaused=0;
    }
}
static void level_write(unsigned id,unsigned base,unsigned end,unsigned cursor,
                        unsigned flags,float ea,const int *bins,const float *gain,
                        const float samples[][2]){
    unsigned meta[]={levelIndex,id,base,end,cursor,flags};
    unsigned char routes[8];
    for(int j=0;j<8;j++) routes[j]=(unsigned char)bins[j];
    if(!levelFile) return;
    if(fwrite(&levelTime,8,1,levelFile)!=1 || fwrite(meta,24,1,levelFile)!=1 ||
       fwrite(&ea,4,1,levelFile)!=1 || fwrite(routes,8,1,levelFile)!=1 ||
       fwrite(gain,32,1,levelFile)!=1 || fwrite(samples,256,1,levelFile)!=1 ||
       (levelBytes+=332)>=512u*1024*1024){
        fclose(levelFile); levelFile=NULL;
    }
}
