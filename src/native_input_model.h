#ifndef THIRDAGE_NATIVE_INPUT_MODEL_H
#define THIRDAGE_NATIVE_INPUT_MODEL_H
#include <stdint.h>
#include <string.h>

/* Host-side opaque handles. Never expose native pointers to guest code. */
typedef struct ThirdAgeInputModel {
    uint32_t observed, next;
    uint32_t handles[32];
    uint8_t ports[32];
} ThirdAgeInputModel;
static inline void ta_input_reset(ThirdAgeInputModel *m) {
    memset(m, 0, sizeof(*m)); m->next = 1;
}
static inline void ta_input_changes(ThirdAgeInputModel *m, uint32_t connected,
                                    uint32_t *added, uint32_t *removed) {
    connected &= 15;
    *added = connected & ~m->observed;
    *removed = m->observed & ~connected;
    for (unsigned i=0;i<32;i++)
        if (m->handles[i] && !((connected >> m->ports[i]) & 1))
            m->handles[i] = 0;
    m->observed = connected;
}
static inline uint32_t ta_input_open(ThirdAgeInputModel *m, unsigned port, uint32_t connected) {
    if (port >= 4 || !(connected & (1u << port))) return 0;
    for (unsigned i=0;i<32;i++) if (!m->handles[i]) {
        if (m->next >= 0x0fffffffu) return 0; /* no stale-token reuse */
        m->handles[i] = 0x70000000u | m->next++;
        m->ports[i] = (uint8_t)port;
        return m->handles[i];
    }
    return 0;
}
static inline int ta_input_port(ThirdAgeInputModel *m, uint32_t token) {
    if (!token) return -1;
    for (unsigned i=0;i<32;i++) if (m->handles[i] == token) return m->ports[i];
    return -1;
}
static inline void ta_input_close(ThirdAgeInputModel *m, uint32_t token) {
    for (unsigned i=0;i<32;i++) if (m->handles[i] == token) m->handles[i] = 0;
}
static inline void ta_input_u16(uint8_t *p, uint16_t v) {
    p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8);
}
static inline void ta_input_u32(uint8_t *p, uint32_t v) {
    ta_input_u16(p,(uint16_t)v); ta_input_u16(p+2,(uint16_t)(v>>16));
}
/* Original XInput state is 4-byte packet + 18-byte gamepad, not host padding. */
static inline void ta_input_pack(uint8_t out[22], uint32_t packet, uint16_t buttons,
                                const uint8_t analog[8], const int16_t axes[4]) {
    ta_input_u32(out,packet); ta_input_u16(out+4,buttons);
    memcpy(out+6,analog,8);
    for (unsigned i=0;i<4;i++) ta_input_u16(out+14+2*i,(uint16_t)axes[i]);
}
#endif
