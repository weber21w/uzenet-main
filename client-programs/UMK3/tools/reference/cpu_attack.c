/* GPL-3.0-or-later. MKDRONE d_attack and its four distance selections.
 * Leaf actions name source process entries, not simulated pad commands.
 * Snapshot classifiers, locomotion, combat, d_beware and scheduler still need
 * integration. Initial native RNG/call ordering outside this entry is unknown.
 */
#include "cpu_attack.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#define AI_ROM PROGMEM
#define AI_BYTE(p,n) pgm_read_byte((p)+(n))
#define AI_WORD(p,n) pgm_read_word((p)+(n))
#else
#define AI_ROM
#define AI_BYTE(p,n) ((p)[n])
#define AI_WORD(p,n) ((p)[n])
#endif
static const uint8_t very_close[] AI_ROM={UMK3_AI_ELBOW,UMK3_AI_KNEE,UMK3_AI_SLAM,UMK3_AI_STALK_CROSS};
static const uint8_t close_normal[] AI_ROM={UMK3_AI_SWEEP,UMK3_AI_LOW_KICK,UMK3_AI_STALK_CROSS,UMK3_AI_RAPID_LOW,UMK3_AI_WALK_COMBOS,UMK3_AI_PROPEL};
static const uint8_t close_hard[] AI_ROM={UMK3_AI_LOW_KICK,UMK3_AI_STALK_CROSS,UMK3_AI_RAPID_LOW,UMK3_AI_WALK_COMBOS,UMK3_AI_PROPEL};
static const uint8_t far[] AI_ROM={UMK3_AI_STALK_CLOSE,UMK3_AI_RUN_CLOSE,UMK3_AI_PERHAPS_FLIP_KICK,UMK3_AI_ZAP,UMK3_AI_PROPEL};
static const uint8_t very_far[] AI_ROM={UMK3_AI_FORWARD_FLIP,UMK3_AI_RUN_CLOSE,UMK3_AI_RUN_CLOSE,UMK3_AI_ZAP};
static const uint16_t cornered_odds[] AI_ROM={100,100,100,600,650,700,750,800,800,850};
static const uint16_t air_odds[] AI_ROM={100,100,100,250,333,550,600,700,750,750};
static const uint16_t kano_odds[] AI_ROM={100,100,350,500,600,650,750,750,750,750};
static uint8_t choose(Umk3Random *rng,const uint8_t *table,uint8_t count){return AI_BYTE(table,umk3_randu(rng,count)-1u);}
static uint8_t air_counter(Umk3Random *rng,const Umk3CpuAttackInput *in){return in->opponent_airborne && umk3_randper(rng,AI_WORD(air_odds,in->difficulty));}
static uint8_t zone(Umk3Random *rng,const Umk3CpuAttackInput *in){return in->clock_tens>3 && umk3_randper(rng,300);}
uint8_t umk3_cpu_kano_counter(Umk3Random *rng,const Umk3CpuAttackInput *in){return in->kano_charging && umk3_randper(rng,AI_WORD(kano_odds,in->difficulty));}
uint8_t umk3_cpu_attack_close(Umk3Random *rng,const Umk3CpuAttackInput *in){
    if(in->difficulty>9)return UMK3_AI_INVALID;
    if(air_counter(rng,in))return in->towards?UMK3_AI_JUMP_UP_KICK:UMK3_AI_FORWARD_FLIP_KICK;
    if(umk3_cpu_kano_counter(rng,in))return UMK3_AI_RUN_NOW;
    return in->difficulty>4?choose(rng,close_hard,5):choose(rng,close_normal,6);
}
uint8_t umk3_cpu_attack(Umk3Random *rng,const Umk3CpuAttackInput *in){
    if(in->difficulty>9)return UMK3_AI_INVALID;
    if(in->cornered)return umk3_randper(rng,AI_WORD(cornered_odds,in->difficulty))?UMK3_AI_RUN_CLOSE:UMK3_AI_STALK_CLOSE;
    if(in->distance<55){
        if(air_counter(rng,in))return UMK3_AI_JUMP_UP_KICK;
        if(umk3_cpu_kano_counter(rng,in))return UMK3_AI_SLAM;
        if(zone(rng,in))return UMK3_AI_ZONE_RETREAT;
        return choose(rng,very_close,4);
    }
    if(in->distance<96)return umk3_cpu_attack_close(rng,in);
    if(in->distance<192){
        if(zone(rng,in))return UMK3_AI_ZONE_RETREAT;
        if(air_counter(rng,in))return UMK3_AI_FORWARD_FLIP;
        return choose(rng,far,5);
    }
    /* is_towards_me precedes q_airborn_counter; short-circuit consumes no
       airborne probability roll when the opponent is already moving in. */
    if(in->towards || air_counter(rng,in)){
        if(zone(rng,in))return UMK3_AI_ZONE_RETREAT;
        return choose(rng,very_far,in->difficulty>=6?3:4);
    }
    return choose(rng,very_far,4);
}
