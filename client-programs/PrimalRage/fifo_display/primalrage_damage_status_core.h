/* Ordinary native $17d4e eligibility and $18a54 status countdown.
 * Prototype only: callers still own activation phase, interrupts, persistence,
 * damage integration and the native service gate. No game build includes it. */
#ifndef PRIMALRAGE_DAMAGE_STATUS_CORE_H
#define PRIMALRAGE_DAMAGE_STATUS_CORE_H
#include <stdint.h>
#define PRIMAL_DAMAGE_STATUS_DURATION 1200
static uint8_t PrimalDamageStatusEligible(int16_t counter,uint8_t own_damage,uint8_t other_damage,uint8_t own_cpu,uint8_t other_cpu){
    return counter<=0&&!own_cpu&&!other_cpu&&own_damage>84&&own_damage<120&&(int16_t)own_damage-other_damage>60;
}
static uint16_t PrimalDamageStatusClock(int16_t counter){
    return counter>0?(uint16_t)(counter-1):0;
}
/* $14644: repeat stun, combo tier unless attacker boosted, attacker boost
 * takes priority over defender reduction, then CPU bonuses and stun units.
 * Direct life conversion and the separate defender health flag are outside
 * this percentage-damage/stun helper. Verified input ranges fit one byte. */
static uint16_t PrimalDamageStatusImpact(uint8_t base_damage,uint8_t base_stun,uint8_t total,uint8_t hits,
        uint8_t attacker_boost,uint8_t defender_boost,uint8_t cpu_damage_bonus,uint8_t cpu_stun_bonus){
    uint16_t damage=base_damage,stun=base_stun;
    if(hits>4)stun>>=2;else if(hits>2)stun>>=1;
    if(total>=40&&!attacker_boost){
        if(total>70)damage>>=3;else if(total>60)damage>>=2;else if(total>50)damage>>=1;else damage=damage*3/4;
        stun=0;
    }else{
        if(attacker_boost){damage+=damage*40/100;stun+=stun*40/100;}
        else if(defender_boost){damage-=damage*15/100;stun-=stun*15/100;}
        damage+=damage*cpu_damage_bonus/100;stun+=stun*cpu_stun_bonus/100;
    }
    return damage|((stun*68/100)<<8);
}
#endif
