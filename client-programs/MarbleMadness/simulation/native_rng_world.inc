typedef char RngTailLayout[offsetof(MmNativeRngSchedule,counter)==3 && offsetof(MmNativeRngSchedule,disabled)==11?1:-1];
/* Included after private Read/Write. The pointer is valid only inside
   SimStep's staged simulation phase; RNG draws cannot escape that lifetime. */
#if defined(__AVR__) && defined(MM_WORLD_ZERO_CACHE_BSS)
__attribute__((section(".bss.mm_zero_gap")))
#endif
MmWorldRngWork *mm_world_rng_work;
#ifdef __AVR__
extern uint8_t RngPad(uint16_t pad);
#else
static uint8_t RngPad(uint16_t pad){
    return (pad&PAD_RIGHT?1:0)|(pad&PAD_LEFT?2:0)|(pad&PAD_DOWN?4:0)|
        (pad&PAD_UP?8:0)|(pad&PAD_START?16:0)|(pad&PAD_SELECT?32:0)|
        (pad&PAD_B?64:0)|(pad&PAD_A?128:0);
}
#endif

void MmWorldRngPrepare(const Simulation *s,const uint16_t pads[2]){
    MmNativeRngScheduleFrame *f=&mm_world_rng_work->frame;
    f->entropy.pad0b=RngPad(pads[0]);f->entropy.pad0c=RngPad(s->player[0].previous);
    /* Explicit deterministic entropy policy, observed in six native starts.
       UI/interrupt timing must never mutate rollback RNG inputs. */
    f->entropy.aux07=255;f->entropy.aux08=f->entropy.aux09=0;
    f->entropy.clock=s->world_clock;f->course=s->course;f->two_players=s->count==2;
    for(uint8_t seat=0;seat<2;++seat){
        const Marble *p=s->player+seat;
        f->active[seat]=seat<s->count && !SimTimedOut(p);
        f->behavior[seat]=seat>=s->count || SimDone(p)?0:s->respawn[seat].state?s->respawn[seat].state:1;
    }
}
uint8_t MmWorldRngRead(const Simulation *s,uint8_t out[10]){
    return Read(s,offsetof(MmActorWorld,rng),out,10);
}
uint8_t MmWorldRngWrite(Simulation *s,const uint8_t in[10]){
    if(!Write(s,offsetof(MmActorWorld,rng),in,10))return 0;
#ifndef MM_WORLD_EXTERNAL
    s->world_hash=MmWorldDigest(s);
#endif
    return 1;
}
static void RngBody(Simulation *s,const MmNativeRng *r){
    s->random=r->middle|((uint16_t)r->tail<<8);
}
uint8_t MmWorldRandom(Simulation *s){
    MmWorldRngWork *work=mm_world_rng_work;
    uint8_t value=MmNativeRngNext(&work->state.random,&work->frame.entropy);
    RngBody(s,&work->state.random);return value;
}
uint8_t MmWorldRngDisabled(void){return mm_world_rng_work->state.disabled;}
static uint8_t RngBefore(Simulation *s){
    MmWorldRngWork *work=mm_world_rng_work;MmNativeRngSchedule *r=&work->state;
    if(!MmWorldRngRead(s,(uint8_t *)(void *)r+2))return 0;
    r->random.head=r->random.tail;r->random.middle=s->random;r->random.tail=s->random>>8;
    if(MmNativeRngBeforeWork(r,&work->frame)&MM_NATIVE_RNG_EXPIRED)
        for(uint8_t seat=0;seat<2;++seat)if(work->frame.active[seat]){
            Marble *p=s->player+seat;uint8_t time=SimTime(p)+10;SimSetTime(p,time<100?time:99);
        }
    RngBody(s,&r->random);return 1;
}
static uint8_t RngAfter(Simulation *s){
    MmWorldRngWork *work=mm_world_rng_work;MmNativeRngSchedule *r=&work->state;
    MmNativeRngAfter(r,&work->frame);RngBody(s,&r->random);
    r->random.tail=r->random.head;return MmWorldRngWrite(s,(uint8_t *)(void *)r+2);
}
