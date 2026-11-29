/* Bounded native implementation of the observed first effects node.
 * Q1.23/truncation profile; does not implement the subsequent effects graph. */
#pragma once
#include "audio_resource_model.h"
static inline int32_t ta_audio_signed24(uint32_t v)
{ return (v&0x800000)?(int32_t)(v&0xffffff)-0x1000000:(int32_t)(v&0xffffff); }
static inline enum TaAudioResult ta_audio_gain_node(TaAudioResource *s)
{
    if(!s||!s->loaded)return TA_AUDIO_INVALID;
    uint32_t flags=s->x[0x84],input=s->x[0x85],count=s->x[0x8e];
    if((flags&~3u)||count!=8||input>0x1000-32)return TA_AUDIO_UNSUPPORTED;
    TaAudioResource next=*s;next.x[0x84]|=1;next.x[0x98]=0x8f;
    for(uint32_t channel=0;channel<count;++channel){
        uint32_t dest=next.x[0x86+channel];
        if(dest>0x1000-32)return TA_AUDIO_INVALID;
        int32_t gain=ta_audio_signed24(next.x[0x8f+channel]);
        for(uint32_t sample=0;sample<32;++sample){
            int64_t product=(int64_t)ta_audio_signed24(next.x[input+sample])*gain;
            int64_t value=product/8388608;
            if(product<0&&product%8388608)--value; /* defined floor, no signed shift */
            if(flags&2)value+=ta_audio_signed24(next.x[dest+sample]);
            /* Scaling/saturation modes outside this bounded profile are not guessed. */
            if(value < -8388608 || value > 8388607)return TA_AUDIO_UNSUPPORTED;
            next.x[dest+sample]=(uint32_t)value&0xffffff;
        }
    }
    *s=next;return TA_AUDIO_STAGED; /* processing slice, never full command completion */
}
