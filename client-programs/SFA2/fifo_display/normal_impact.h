#ifndef SFA2_NORMAL_IMPACT_H
#define SFA2_NORMAL_IMPACT_H
#include "normal_moves.h"
#include "impact_data.h"
#if SFA2_COMBAT_SUPPORT
extern uint8_t ImpactByte(const uint8_t *p);
#else
static inline uint8_t ImpactByte(const uint8_t *p){uint8_t v;NormalRead(&v,p,1);return v;}
#endif
#if SFA2_COMBAT_SUPPORT
extern void NormalImpactLoad(uint8_t fighter,uint8_t move,uint8_t age,NormalImpact *v);
#else
static inline void NormalImpactLoad(uint8_t fighter,uint8_t move,uint8_t age,NormalImpact *v){
    NormalMove m=NormalMoveAt(fighter,move);OriginalNormalEntry e;uint8_t i=0;
    if(age)age--;
    for(;;i++){
        NormalRead(&e,&normal_entries[m.first+i],sizeof e);
        if(i+1==m.count||age<e.duration)break;
        age-=e.duration;
    }
    NormalRead(v,&normal_impacts[ImpactByte(&impact_entry_ids[m.first+i])],sizeof *v);
}
#endif
static inline NormalImpact NormalImpactAt(uint8_t fighter,uint8_t move,uint8_t age){
    NormalImpact v;NormalImpactLoad(fighter,move,age,&v);return v;
}
/* C6:3695, reproduced over all 33 defense rows and 128 base values. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t ScaleImpactDamage(uint8_t base,uint8_t defense);
#else
static __attribute__((noinline)) uint8_t ScaleImpactDamage(uint8_t base,uint8_t defense){
    uint8_t damage=((uint16_t)base*(32-defense)+16)>>5;
    return damage?damage:1;
}
#endif
/* Exact table path for ordinary Ryu/Ken normals at the original default
 * damage setting and level-16 modifiers. RNG draws are supplied explicitly. */
#if SFA2_COMBAT_SUPPORT
extern uint8_t NormalDamageFrom(const NormalImpact *v,uint8_t attacker_hp,uint8_t defender_hp,uint8_t combo,uint8_t r1,uint8_t r2);
#else
static inline uint8_t NormalDamageFrom(const NormalImpact *v,uint8_t attacker_hp,uint8_t defender_hp,uint8_t combo,uint8_t r1,uint8_t r2){
    uint8_t variance=attacker_hp<48?v->low_variance:v->variance;
    uint8_t base=v->base+ImpactByte(&impact_variance[variance*32+(r1&31)]);
    uint8_t defense=ImpactByte(&impact_combo_defense[combo<32?combo:31]);
    if(defender_hp<48)defense+=ImpactByte(&impact_low_health[r2&31]);
    if(defense>32)defense=32;
    return ScaleImpactDamage(base,defense);
}
#endif
static inline uint8_t NormalDamage(NormalImpact v,uint8_t attacker_hp,uint8_t defender_hp,uint8_t combo,uint8_t r1,uint8_t r2){
    return NormalDamageFrom(&v,attacker_hp,defender_hp,combo,r1,r2);
}
static inline uint8_t NormalRecovery(NormalImpact v,uint8_t blocked){
    return ImpactByte(&impact_recovery[v.strength])-blocked;
}
#endif
