#include "audio_gain_node.h"
#include "dsp_exec.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static TaAudioResource state,before;
int main(int argc,char **argv)
{
    CHECK(argc==3);
    unsigned char boot[8192],effect[8192];FILE *f=fopen(argv[1],"rb");CHECK(f);
    CHECK(fread(boot,1,sizeof(boot),f)==sizeof(boot));CHECK(fclose(f)==0);
    f=fopen(argv[2],"rb");CHECK(f);size_t length=fread(effect,1,sizeof(effect),f);
    CHECK(!ferror(f)&&fclose(f)==0);CHECK(length&&length%4==0);
    for(unsigned flags=0;flags<4;++flags){
        CHECK(ta_audio_new_session(&state,flags+1,0x81708810));state.loaded=1;
        state.x[0x84]=flags;state.x[0x85]=0x6d8;state.x[0x8e]=8;
        for(unsigned c=0;c<8;++c){state.x[0x86+c]=0x2d8;state.x[0x8f+c]=(flags&1)?0xc00130:0x3ffed0;}
        for(unsigned i=0;i<32;++i){state.x[0x6d8+i]=(uint32_t)((int)i*7919-120000)&0xffffff;state.x[0x2d8+i]=0x100;}
        DspExec *vm=dsp_exec_create(true);CHECK(vm);
        for(unsigned i=0;i<length/4;++i)CHECK(dsp_exec_write(vm,2,0x171+i,ta_audio_word(effect+i*4)));
        /* Original bootstrap JSR opcode with an explicit diagnostic entry operand.
         * No peripherals, DMA or timing profiles. Stop before the second node. */
        CHECK(dsp_exec_write(vm,2,0,ta_audio_word(boot)));
        CHECK(dsp_exec_write(vm,2,1,0x171));
        for(unsigned i=0;i<0x1000;++i)CHECK(dsp_exec_write(vm,0,i,state.x[i]));
        CHECK(ta_audio_gain_node(&state)==TA_AUDIO_STAGED);
        DspExecSnapshot snapshot={0};unsigned budget=10000;
        do{CHECK(budget--);CHECK(dsp_exec_step(vm));dsp_exec_snapshot(vm,&snapshot);}while(snapshot.pc!=0x194);
        for(unsigned i=0;i<0x1000;++i){uint32_t value;CHECK(dsp_exec_read(vm,0,i,&value));CHECK(value==state.x[i]);}
        dsp_exec_destroy(vm);
    }
    before=state;state.x[0x86]=0xfff;TaAudioResource invalid=state;
    CHECK(ta_audio_gain_node(&state)==TA_AUDIO_INVALID);CHECK(!memcmp(&invalid,&state,sizeof(state)));
    state=before;state.x[0x84]=4;invalid=state;
    CHECK(ta_audio_gain_node(&state)==TA_AUDIO_UNSUPPORTED);CHECK(!memcmp(&invalid,&state,sizeof(state)));
    state=before;state.x[0x84]=2;
    for(unsigned i=0;i<32;++i){state.x[0x6d8+i]=0x7fffff;state.x[0x2d8+i]=0x7fffff;}
    for(unsigned i=0;i<8;++i)state.x[0x8f+i]=0x7fffff;
    invalid=state;CHECK(ta_audio_gain_node(&state)==TA_AUDIO_UNSUPPORTED);
    CHECK(!memcmp(&invalid,&state,sizeof(state)));
    printf("Native gain slice: %u checks; original-instruction comparison, NOT full effects/playback\n",checks);
    return 0;
}
