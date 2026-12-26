// Only immutable material snapshots from this unsubmitted group qualify.
// Never infer identity from addresses across a flush or a release.
static const uint8_t *materialSource[24];
static unsigned materialSize[24],materialReuse;
#ifdef TA_COMBAT_VALIDATE
static unsigned long long checked_reuses, checked_reuse_bytes;
#endif
static int material_differs(unsigned slot,const uint8_t *p,unsigned bytes){
    if(materialSource[slot]!=p || materialSize[slot]!=bytes)
        return memcmp(p,forest.copies[slot],bytes);
#ifdef TA_COMBAT_VALIDATE
    ++checked_reuses;
    checked_reuse_bytes += bytes;
    if (!(checked_reuses % 1000000))
        fprintf(stderr,"[material-check] hits=%llu bytes=%llu flip=%u\n",
                checked_reuses, checked_reuse_bytes, forest.flips);
#endif
#if defined(TA_VERIFY_ASYNC) || defined(TA_COMBAT_VALIDATE)
    if(memcmp(p,forest.copies[slot],bytes)) forest_fail("material changed during collection");
#endif
    materialReuse|=1u<<slot;
    return 0;
}
static void check_sources(void){
    for(unsigned i=0;i<forest.materials;i++)
        if((materialReuse & (1u<<i)) &&
           memcmp(materialSource[i],forest.copies[i],materialSize[i]))
            forest_fail("material changed before upload");
}
