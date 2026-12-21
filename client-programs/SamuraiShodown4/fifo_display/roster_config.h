#ifndef SFA2_ROSTER_CONFIG_H
#define SFA2_ROSTER_CONFIG_H
/* Stable archive identities. Native recovery fixtures default to all fighters;
 * the shipping build explicitly sets SFA2_FULL_ROSTER=0. */
#ifndef SFA2_FULL_ROSTER
#define SFA2_FULL_ROSTER 1
#endif
#define SELECT_COLUMNS (SFA2_FULL_ROSTER?6:5)
static __attribute__((noinline)) uint8_t FighterEnabled(uint8_t id){
#if SFA2_FULL_ROSTER
    (void)id;return 1;
#else
    return id!=14&&id!=16&&id!=17;
#endif
}
static inline uint8_t FighterNext(uint8_t id,uint8_t reverse){
    do {
        if(reverse){if(!id)id=FIGHTER_COUNT;id--;}
        else {id++;if(id==FIGHTER_COUNT)id=0;}
    } while(!FighterEnabled(id));
    return id;
}
#endif
