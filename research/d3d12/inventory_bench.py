"""Offline A/B of scanner bookkeeping. No rendering or guest method execution."""
from pathlib import Path
import sys,subprocess
root=Path(__file__).resolve().parents[2]
src=root/'dump/analysis/shared-entry-party-trace/source/vendor/xboxrecomp/src/kernel/nv2a_pb_scan.c'
out=root/'dump/analysis/d3d12-replay'
scan=src.read_text()
code='#include <stdint.h>\n#include <windows.h>\n#include <stdio.h>\n#include <string.h>\n'
code+=scan[scan.index('#define PB_MAX_METHODS'):scan.index('/* Parse health')]
start=scan.index('static void note(')
code+=scan[start:scan.index('\n}',start)+2]
code+='\n'+Path(__file__).with_name('indexed_note.h').read_text()+'\n'
code+=r'''
static uint32_t pairs[6000000][2],initial[4096][3],expected[4096][3];
static int cold_test(void) {
    int size=0;
    for(int pass=0;pass<2;pass++) {
        memset(s_seen,0,sizeof(s_seen));
        memset(pb_slot,0,sizeof(pb_slot));
        s_seen_count=0;
        void (*record)(unsigned,unsigned)=pass?pb_fast:note;
        for(int i=0;i<2;i++) {
            record(0,0); record(7,16380); record(0,16380);
            record(8,0); record(~0u,0); record(0,3); record(0,16384);
        }
        for(unsigned i=0;i<4096;i++) record(1,i*4);
        record(0,0); record(2,0); record(1,0);
        if(!pass) {
            size=s_seen_count;
            memcpy(expected,s_seen,sizeof(expected));
        } else if(size!=4096 || size!=s_seen_count || memcmp(expected,s_seen,sizeof(expected))) return 0;
    }
    return 1;
}
int main(int argc,char**argv) {
    if(!cold_test()) return 3;
    puts("cold, fallback and overflow matched");
    uint32_t h[3];
    FILE *f=argc==2?fopen(argv[1],"rb"):NULL;
    if(!f || !fread(h,sizeof(h),1,f) || h[0]>h[1] || h[1]>4096 || !h[2] || h[2]>6000000 ||
       !fread(initial,sizeof(initial),1,f) || !fread(expected,sizeof(expected),1,f) ||
       fread(pairs,sizeof(pairs[0]),h[2],f)!=h[2] || fgetc(f)!=EOF) return 1;
    fclose(f);
    LARGE_INTEGER hz,a,b;
    QueryPerformanceFrequency(&hz);
    printf("methods=%u distinct=%u->%u\n",h[2],h[0],h[1]);
    for(int run=0;run<6;run++) {
        int indexed=(run^(run>>1))&1;
        memcpy(s_seen,initial,sizeof(initial));
        s_seen_count=h[0];
        QueryPerformanceCounter(&a);
        if(indexed) {
            memset(pb_slot,0,sizeof(pb_slot));
            for(int i=0;i<s_seen_count;i++) {
                unsigned s=s_seen[i].subch,m=s_seen[i].method;
                if(pb_valid(s,m)) pb_slot[s][m/4]=(uint16_t)(i+1);
            }
            for(unsigned i=0;i<h[2];i++) pb_fast(pairs[i][0],pairs[i][1]);
        } else for(unsigned i=0;i<h[2];i++) note(pairs[i][0],pairs[i][1]);
        QueryPerformanceCounter(&b);
        if(h[1]!=s_seen_count || memcmp(expected,s_seen,sizeof(expected))) return 2;
        printf("%s ms/interval=%.4f table matched\n",indexed?"indexed":"original",
            1000.*(b.QuadPart-a.QuadPart)/hz.QuadPart/47);
    }
    return 0;
}'''
(out/'inventory_bench.c').write_text(code)
dev=Path(r'C:\Program Files\Microsoft Visual Studio\2022\Enterprise\Common7\Tools\VsDevCmd.bat')
subprocess.run(f'call "{dev}" -arch=x64 -no_logo && cl /nologo /O2 /MD /std:c11 /D_CRT_SECURE_NO_WARNINGS inventory_bench.c',cwd=out,shell=True,check=True)
subprocess.run([out/'inventory_bench.exe',Path(sys.argv[1]).resolve()/'inventory.bin'],check=True)
