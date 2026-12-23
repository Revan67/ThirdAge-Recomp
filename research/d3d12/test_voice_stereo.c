#include <assert.h>
#include <math.h>
#include "voice_stereo.h"

int main(void) {
    const float expected[6][2]={{.70710678f,0},{0,.70710678f},{.5f,.5f},
                                {0,0},{.5f,0},{0,.5f}};
    TA_Stereo state={0};
    float dry[2],out[2];
    for (int i=0;i<32;i++) {
        float b[32]={0};
        b[i]=1;
        ta_stereo_pair(&state,b,1,dry,out);
        for(int ch=0;ch<2;ch++) {
            assert(fabsf(out[ch]-(i<6?expected[i][ch]:0))<1e-6f);
            assert(out[ch]==dry[ch]);
        }
    }
    float peak[6]={4,-1,0,0,0,0},quiet[6]={0};
    ta_stereo_pair(&state,peak,1,dry,out);
    assert(fabsf(out[0]-.98f)<1e-6f && fabsf(out[1]+.245f)<1e-6f);
    float initial=state.attenuation;
    for(int i=0;i<3840;i++) ta_stereo_pair(&state,quiet,1,dry,out);
    assert(fabsf(state.attenuation/initial-expf(-1))<.0001f);
    return 0;
}
