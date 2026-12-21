#ifndef SFA2_ROSTER_CONFIG_H
#define SFA2_ROSTER_CONFIG_H
/* Keep archive identities stable. Native recovery fixtures can exercise
 * unfinished fighters, but the AVR game only builds the playable roster. */
#ifndef SFA2_FULL_ROSTER
#ifdef __AVR__
#define SFA2_FULL_ROSTER 0
#else
#define SFA2_FULL_ROSTER 1
#endif
#endif
#if defined(__AVR__) && SFA2_FULL_ROSTER
#error Unfinished fighters are only available in native recovery fixtures
#endif
#define SELECT_COLUMNS (SFA2_FULL_ROSTER?6:7)
static __attribute__((noinline)) uint8_t FighterEnabled(uint8_t id){
#if SFA2_FULL_ROSTER
    (void)id;return 1;
#else
    return id!=5&&id!=14&&id!=16&&id!=17;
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
