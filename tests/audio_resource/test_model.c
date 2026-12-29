#include "audio_resource_model.h"
#include "apu_vp_sample_backing.h"
#include "apu_dsp_physical_map.h"
#include <stdio.h>
#include <stdlib.h>
static unsigned checks;
#define CHECK(x) do{++checks;if(!(x)){fprintf(stderr,"line %u: %s\n",__LINE__,#x);exit(1);}}while(0)
static TaAudioResource s,before;

int main(void)
{
    const uint8_t low[] = {0x80, 0x3f}, contiguous[] = {0, 0};
    CHECK(mcpx_vp_sample_backing(0,0,0,2,low,2,contiguous,2)==low);
    CHECK(mcpx_vp_sample_backing(0x80000000u,0,0,2,low,2,contiguous,2)==contiguous);
    CHECK(!mcpx_vp_sample_backing(0x80001000u,0,0,2,low,2,contiguous,2));
    CHECK(!mcpx_vp_sample_backing(0x80000000u,0,1,2,low,2,contiguous,2));
    CHECK(!mcpx_vp_sample_backing(0x80000000u,0,0xfff,2,low,2,contiguous,2));
    unsigned char p[]={1,2,3,0xff,4,5,6,0},r[]={7,8,9,0,10,11,12,0};
    uint32_t h[]={0,2,0x820,2,3,0};
    CHECK(ta_audio_stage(&s,0,0,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_INVALID);
    CHECK(ta_audio_new_session(&s,1,0x804d0810));
    CHECK(!ta_audio_new_session(&s,1,0x81708810));
    CHECK(ta_audio_stage(&s,1,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(s.loaded&&s.program[0x171]==0x30201&&s.program[0x172]==0x60504);
    CHECK(s.x[0x80]==0x90807&&s.x[0x81]==0xc0b0a);
    h[0]=1;h[4]=2;
    CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,4)==TA_AUDIO_INVALID);
    before=s;
    CHECK(ta_audio_stage(&s,0,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_STALE);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(s.x[0x80]==0x90807&&s.x[0x81]==0x90807&&s.x[0x82]==0xc0b0a);
    for(unsigned i=0;i<5;++i){
        before=s;uint32_t save=h[i];h[i]=0xffffffff;
        CHECK(ta_audio_stage(&s,1,s.owner,h,NULL,0,r,sizeof(r))!=TA_AUDIO_STAGED);
        CHECK(!memcmp(&before,&s,sizeof(s)));h[i]=save;
    }
    CHECK(ta_audio_new_session(&s,2,0x81708810));
    CHECK(!s.loaded&&s.x[0x80]==0&&s.program[0x171]==0);
    before=s;
    CHECK(ta_audio_stage(&s,1,0x804d0810,h,NULL,0,r,sizeof(r))==TA_AUDIO_STALE);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    CHECK(ta_audio_stage(&s,2,s.owner,h,NULL,0,r,sizeof(r))==TA_AUDIO_UNSUPPORTED);
    h[0]=0;h[4]=3;
    CHECK(ta_audio_stage(&s,2,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STAGED);
    CHECK(ta_audio_stage(&s,2,0x804d0810,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_STALE);
    h[5]=1;before=s;
    CHECK(ta_audio_stage(&s,2,s.owner,h,p,sizeof(p),r,sizeof(r))==TA_AUDIO_UNSUPPORTED);
    CHECK(!memcmp(&before,&s,sizeof(s)));
    puts("Native resource staging only: no guest ACK, DSP execution or effects output");
    printf("%u checks passed\n",checks);return 0;
}
