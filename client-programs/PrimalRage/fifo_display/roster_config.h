#ifndef SFA2_ROSTER_CONFIG_H
#define SFA2_ROSTER_CONFIG_H
/* Stable archive identities. Native recovery fixtures default to all fighters;
 * the shipping build explicitly sets SFA2_FULL_ROSTER=0. */
#ifndef SFA2_FULL_ROSTER
#define SFA2_FULL_ROSTER 1
#endif
#define SELECT_COLUMNS (SFA2_FULL_ROSTER?6:5)
#define PRIMAL_FIGHTERS 7
#if defined(PRIMAL_RAGE) && defined(__AVR__)
/* Pure ABI-preserving byte predicate; CPI supplies the carry for ADC.
 * Every interrupt preserves SREG. No interrupt mask or stack adjustment. */
static __attribute__((naked,noinline,section(".primal_status_filler"))) uint8_t FighterEnabled(uint8_t id){
    __asm__("cpi r24,7\n\tldi r24,0\n\tadc r24,__zero_reg__\n\tret");
}
#else
static __attribute__((noinline)) uint8_t FighterEnabled(uint8_t id){
#if defined(PRIMAL_RAGE)
    return id<PRIMAL_FIGHTERS;
#elif SFA2_FULL_ROSTER
    (void)id;return 1;
#else
    return id!=14&&id!=16&&id!=17;
#endif
}
#endif
static inline uint8_t FighterNext(uint8_t id,uint8_t reverse){
#ifdef PRIMAL_RAGE
    if(reverse)return id?id-1:PRIMAL_FIGHTERS-1;
    return id+1==PRIMAL_FIGHTERS?0:id+1;
#else
    do {
        if(reverse){if(!id)id=FIGHTER_COUNT;id--;}
        else {id++;if(id==FIGHTER_COUNT)id=0;}
    } while(!FighterEnabled(id));
    return id;
#endif
}
#endif
