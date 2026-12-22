// Single scanner owner. Entries are append-only. Zero means no cached slot.
#if PB_MAX_METHODS > 65535
#error Method inventory exceeds the one-based index
#endif
static uint16_t pb_slot[8][4096];
static int pb_valid(unsigned s,unsigned m) {return s<8 && m<16384 && !(m&3);}
static void pb_fast(unsigned s,unsigned m) {
    if(!pb_valid(s,m)) { note(s,m); return; }
    uint16_t *entry=&pb_slot[s][m/4];
    if(*entry) { ++s_seen[*entry-1].count; return; }
    int before=s_seen_count;
    note(s,m);
    if(s_seen_count>before) *entry=(uint16_t)s_seen_count;
}
