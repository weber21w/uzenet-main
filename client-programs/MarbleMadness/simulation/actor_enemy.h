#pragma once
#include "actor_black_control.h"
#if !defined(__AVR__) || DIRECT_COURSE==1 || DIRECT_COURSE==2 || DIRECT_COURSE==3 || DIRECT_COURSE==5
#define MM_ENEMY_COURSE 1
#endif
#if !defined(__AVR__) || DIRECT_COURSE==1 || DIRECT_COURSE==2
#define MM_ENEMY_EATERS 1
#endif
#if !defined(__AVR__) || DIRECT_COURSE==2 || DIRECT_COURSE==5
#define MM_ENEMY_SLIMES 1
#endif
#if !defined(__AVR__) || DIRECT_COURSE==3
#define MM_ENEMY_HAMMERS 1
#endif

typedef struct __attribute__((packed)) {
    MmBlackFrame base;
    uint16_t projectile_depth,random;
    uint8_t two_players,fractions[4],player_parameter[2];
} MmEnemyFrame;
/* The six extra bytes fit the existing 80-byte disposable world workspace. */
typedef struct __attribute__((packed)) {
    MmBlackEffects base;
    uint16_t anchor[2];
    uint8_t capture,jump;
} MmEnemyEffects;
/* Original 10/16 and their 17/18/19/26/29 continuations, and hammer41.
   All cross-player transitions and audio writes are explicit returned intents. */
uint8_t MmEnemyControllerWork(MmBlackState *,MmBlackControlPlayer [2],
                             const MmEnemyFrame *,MmEnemyEffects *);
uint8_t MmEnemyNavigation(MmSpawnActor *,uint8_t,uint8_t);
static inline uint8_t MmEnemyKind(uint8_t k){
    return k==10 || (k>=16 && k<=19) || k==26 || k==29 || k==41;
}
