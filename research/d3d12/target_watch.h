// Diagnostic only. Sample previously published addresses exclusively
// while they are being accessed as live guest surfaces.
#ifdef TA_TARGET_WATCH
static const unsigned probes[]={16*640+32,45*640+125,185*640+490,
                               242*640+320,370*640+460,463*640+607};
static struct TargetWatch {
    const unsigned *ptr;
    unsigned values[6],flip,stage,change,mask,info,last,lastInfo;
} watchers[8];
static unsigned nextWatch;
static struct TargetWatch *find_watch(const unsigned *p){
    for(unsigned i=0;i<8;++i) if(watchers[i].ptr==p) return watchers+i;
    return NULL;
}
static void watch_sample(struct TargetWatch *w,unsigned stage,unsigned info){
    for(unsigned i=0;i<6;++i){
        unsigned v=w->ptr[probes[i]];
        if(v!=w->values[i] && !w->stage){
            w->stage=stage; w->info=info;
            w->change=v;
        }
        if(v!=w->values[i]) { w->mask|=1u<<i; w->last=stage; w->lastInfo=info; }
        w->values[i]=v;
    }
}
void watch_publish(const unsigned *ptr){
    struct TargetWatch *w=find_watch(ptr);
    if(!w) return;
    w->last=w->lastInfo=w->stage=w->mask=w->info=w->change=0;
    for(unsigned i=0;i<6;++i) w->values[i]=ptr[probes[i]];
}
void watch_write(const void *ptr,unsigned stage,unsigned info){
    struct TargetWatch *w=find_watch((const unsigned*)ptr);
    if(w) watch_sample(w,stage,info);
}
void watch_acquire(const unsigned *p,unsigned flip,unsigned prior,unsigned plane){
    struct TargetWatch *w=find_watch(p);
    if(!w){
        w=watchers+(nextWatch++%8);
        w->ptr=p;
        watch_publish(p);
    }
    if(prior){
        watch_sample(w,5,0);
        if(flip>=2700 && flip<5500){
            unsigned uniform=1,v=p[probes[0]];
            for(unsigned y=16;y<464 && uniform;++y)
                for(unsigned x=32;x<608;++x) if(p[y*640+x]!=v){uniform=0;break;}
            fprintf(stderr,"[writer] %u %u %u %x %08x %08x %08x %08x %u %u %08x\n",
                flip,plane,w->stage,w->mask,w->info,w->change,v,p[probes[3]],uniform,w->last,w->lastInfo);
        }
    }
    w->flip=flip;
}
#endif
