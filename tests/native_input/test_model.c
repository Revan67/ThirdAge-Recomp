#include "native_input_model.h"
#include <stdio.h>
static unsigned checks, failures;
#define CHECK(x) do { checks++; if (!(x)) { failures++; fprintf(stderr,"line %d\n",__LINE__); } } while(0)
int main(void) {
    ThirdAgeInputModel m; uint32_t a,r; ta_input_reset(&m);
    ta_input_changes(&m,5,&a,&r); CHECK(a==5 && r==0);
    ta_input_changes(&m,5,&a,&r); CHECK(a==0 && r==0);
    uint32_t t=ta_input_open(&m,2,5); CHECK(t && ta_input_port(&m,t)==2);
    CHECK(!ta_input_open(&m,1,5)); CHECK(!ta_input_open(&m,4,15));
    ta_input_changes(&m,1,&a,&r); CHECK(r==4 && ta_input_port(&m,t)==-1);
    uint32_t u=ta_input_open(&m,2,5); CHECK(u && u!=t);
    ta_input_close(&m,u); CHECK(ta_input_port(&m,u)==-1);
    uint8_t analog[8]={0,1,2,127,128,254,255,33}; int16_t axes[4]={-32768,-1,0,32767};
    uint8_t output[24]; memset(output,0xCD,sizeof output);
    for (unsigned mask=0;mask<256;mask++) {
        ta_input_pack(output+1,0x12345678,(uint16_t)mask,analog,axes);
        CHECK(output[0]==0xCD && output[23]==0xCD);
        CHECK(output[1]==0x78 && output[4]==0x12);
        CHECK(output[5]==mask && output[6]==0);
        CHECK(memcmp(output+7,analog,8)==0);
        CHECK(output[15]==0 && output[16]==0x80);
        CHECK(output[17]==255 && output[18]==255);
        CHECK(output[21]==255 && output[22]==0x7f);
    }
    ta_input_reset(&m);
    for (unsigned i=0;i<32;i++) CHECK(ta_input_open(&m,i%4,15)!=0);
    CHECK(ta_input_open(&m,0,15)==0);
    printf("%u checks, %u failures\n",checks,failures); return failures?1:0;
}
