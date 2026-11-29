/* Isolated native resource-state candidate. No guest memory, ACK or playback.
 * Staging original program words is NOT execution of their effects. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>

enum TaAudioResult { TA_AUDIO_STAGED, TA_AUDIO_STALE, TA_AUDIO_INVALID,
                     TA_AUDIO_UNSUPPORTED };
typedef struct TaAudioResource {
    uint64_t generation;
    uint32_t owner, program_words, program[0x800], x[0x1000];
    int loaded;
} TaAudioResource;

static inline uint32_t ta_audio_word(const unsigned char *p)
{ return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16); }

/* Host session invalidation, not a claim about hardware reset register bits.
 * Generation is supplied by the serialized owner and must increase. */
static inline int ta_audio_new_session(TaAudioResource *s,uint64_t generation,uint32_t owner)
{
    if(!s||!generation||generation<=s->generation||!owner) return 0;
    memset(s,0,sizeof(*s));s->generation=generation;s->owner=owner;return 1;
}

/* Header comes from the original six padded words at scratch800. Program and
 * resource are the already-resolved source spans, never masked physical aliases.
 * All validation precedes mutation. High source bytes are padding, as in the
 * original format6 diagnostic decoder; arithmetic uses the low24 bits. */
static inline enum TaAudioResult ta_audio_stage(TaAudioResource *s,
    uint64_t generation,uint32_t owner,const uint32_t h[6],
    const unsigned char *program,size_t program_bytes,
    const unsigned char *resource,size_t resource_bytes)
{
    if(!s||!h||!s->generation||!s->owner) return TA_AUDIO_INVALID;
    if(generation!=s->generation||owner!=s->owner) return TA_AUDIO_STALE;
    if(h[4]!=2&&h[4]!=3) return TA_AUDIO_UNSUPPORTED;
    if(h[5]) return TA_AUDIO_UNSUPPORTED; /* no invented semantics for reserved input */
    if(h[0]>0xf80||!h[3]||h[3]>0xf80-h[0]||!resource||
       resource_bytes!=(size_t)h[3]*4||h[2]%4) return TA_AUDIO_INVALID;
    if(h[4]==3) {
        if(h[0]!=0||!h[1]||h[1]>0x800-0x171||!program||
           program_bytes!=(size_t)h[1]*4) return TA_AUDIO_INVALID;
    } else {
        if(!s->loaded) return TA_AUDIO_UNSUPPORTED;
        if(h[1]!=s->program_words||program_bytes) return TA_AUDIO_INVALID;
    }
    if(h[4]==3) {
        memset(s->program,0,sizeof(s->program));memset(s->x,0,sizeof(s->x));
        for(uint32_t i=0;i<h[1];++i)s->program[0x171+i]=ta_audio_word(program+i*4);
        s->program_words=h[1];s->loaded=1;
    }
    for(uint32_t i=0;i<h[3];++i)s->x[0x80+h[0]+i]=ta_audio_word(resource+i*4);
    return TA_AUDIO_STAGED; /* never means command complete or audio produced */
}
