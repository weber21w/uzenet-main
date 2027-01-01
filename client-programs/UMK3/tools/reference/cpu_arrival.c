/* GPL-3.0-or-later. MKDRONE stalk/run/crossover/walk-combo continuations. */
#include "cpu_arrival.h"
uint8_t umk3_cpu_arrive(Umk3Random *rng,const Umk3CpuAttackInput *in,
                      uint8_t parent,uint16_t remaining,uint8_t short_query){
    uint32_t choice;
    if(in->difficulty>9)return UMK3_AI_INVALID;
    switch(parent){
    case UMK3_AI_STALK_CLOSE:
        return umk3_cpu_attack_close(rng,in);
    case UMK3_AI_RUN_CLOSE:case UMK3_AI_RUN_NOW:
        /* Same anti-Kano test/table used by nr_kano_abuser_check. Calling
           close selection would add unrelated air and distance queries. */
        if(umk3_cpu_kano_counter(rng,in))return UMK3_AI_SLAM;
        if(in->difficulty>=5){
            choice=umk3_randu(rng,3);
            return choice==1?UMK3_AI_ELBOW:choice==2?UMK3_AI_KNEE:UMK3_AI_SLAM;
        }
        if(short_query)return UMK3_AI_KNEE;
        choice=umk3_randu(rng,4);
        return choice==1?UMK3_AI_ELBOW:choice<=3?UMK3_AI_KNEE:UMK3_AI_SWEEP;
    case UMK3_AI_STALK_CROSS:
        return remaining?UMK3_AI_CROSSOVER_KICK:UMK3_AI_REACTION_EXIT;
    case UMK3_AI_WALK_COMBOS:
        /* dist_retp returns SYSTEM_ZERO_SET on arrival AND timeout. */
        return UMK3_AI_REACTION_EXIT;
    default:return UMK3_AI_INVALID;
    }
}
