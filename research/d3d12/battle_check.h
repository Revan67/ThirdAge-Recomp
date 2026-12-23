// Diagnostic only. Run software on the actual target, D3D12 on a
// pitch-identical private copy. Keep software results for sampled groups.
static unsigned battle_kind, battle_check;
static uint32_t battle_copy[2][640*464];
static void battle_start(unsigned kind, uint8_t *zeta) {
    battle_kind=kind;
#ifdef TA_BATTLE_SPEED
#ifdef TA_VERIFY_BLEND
    battle_check=kind>=10 && forest.flips%7==0;
#else
    battle_check=0;
#endif
#else
    // The short attack burst can fall entirely between periodic checks.
    static unsigned particleSamples[4];
    int particle=(kind>=6 && kind<=9) && particleSamples[kind-6]<8;
    battle_check=kind && forest.enabled && !forest.paired && (particle || forest.flips%97==0);
    if (battle_check && particle) ++particleSamples[kind-6];
#endif
    if (!battle_check) return;
    for (unsigned y=16;y<464;y++) {
        memcpy(battle_copy[0]+640*y,s_surface+y*2560,608*4);
        memcpy(battle_copy[1]+640*y,zeta+y*2560,608*4);
    }
}
static void battle_compare(void) {
    unsigned diff=0, beyond=0, peak=0, zd=0, zp=0, stencil=0;
    uint32_t *color=(uint32_t*)((uint8_t*)xbox_GetMemoryOffset()+forest.offset);
    for(unsigned y=16;y<464;y++) for(unsigned i=y*640+32;i<y*640+608;i++){
        uint32_t a=battle_copy[0][i],b=color[i];
        if(a!=b){
            unsigned d=0;
            for(int k=0;k<32;k+=8){
                unsigned v=abs((int)((a>>k)&255)-(int)((b>>k)&255));
                if(v>d)d=v;
            }
            diff++; beyond+=d>2; if(d>peak)peak=d;
        }
        a=battle_copy[1][i]; b=((uint32_t*)forest.zeta)[i];
        stencil+=(a&255)!=(b&255);
        unsigned delta=abs((int)(a>>8)-(int)(b>>8));
        zd+=delta!=0; if(delta>zp)zp=delta;
    }
    fprintf(stderr,"[battle-check] flip=%u kind=%u tris=%u diff=%u beyond2=%u peak=%u depth=%u zpeak=%u stencil=%u\n",
        forest.flips,battle_kind,forest.draw.vertex_count/3,diff,beyond,peak,zd,zp,stencil);
}
