/* GPL-3.0-or-later. Portable C interpreter; AVR may bind reads to SPI.
   cpu_attack.c/cpu_arrival.c remain the independent direct-C references. */
#include "cpu_program.h"
#ifndef UMK3_CPU_PROGRAM_READ
#include <string.h>
#define UMK3_CPU_PROGRAM_READ(data,offset,dst,bytes) memcpy(dst,(data)+(offset),bytes)
#endif
uint8_t umk3_cpu_program(Umk3Random *rng,const Umk3CpuAttackInput *in,
                         const uint8_t *data,uint8_t entry,
                         uint16_t remaining,uint8_t short_query){
    uint8_t node[4],result,budget=64;
    uint16_t probability;
    if(in->difficulty>9)return UMK3_AI_INVALID;
    while(entry<UMK3_CP_RETURN&&budget--){
        UMK3_CPU_PROGRAM_READ(data,(uint16_t)entry*4,node,4);
        switch(node[0]){
        case UMK3_CP_DISTANCE:result=in->distance<node[1];break;
        case UMK3_CP_DIFFICULTY:result=in->difficulty>=node[1];break;
        case UMK3_CP_CORNER:result=in->cornered;break;
        case UMK3_CP_AIR:
            if(!in->opponent_airborne){result=0;break;}
            goto probability;
        case UMK3_CP_KANO:
            if(!in->kano_charging){result=0;break;}
            /* fall through */
        case UMK3_CP_CHANCE:
        probability:
            /* Decode little endian explicitly; portable host need not be. */
            UMK3_CPU_PROGRAM_READ(data,node[1]+(uint16_t)in->difficulty*2,node,2);
            probability=(uint16_t)node[0]|((uint16_t)node[1]<<8);
            result=umk3_randper(rng,probability);break;
        case UMK3_CP_ZONE:result=in->clock_tens>3&&umk3_randper(rng,300);break;
        case UMK3_CP_TOWARDS:result=in->towards;break;
        case UMK3_CP_CHOOSE:
            if(!node[2])return UMK3_AI_INVALID;
            probability=node[1]+(uint16_t)umk3_randu(rng,node[2])-1;
            UMK3_CPU_PROGRAM_READ(data,probability,&entry,1);return entry;
        case UMK3_CP_SHORT:result=short_query;break;
        case UMK3_CP_REMAINING:result=!!remaining;break;
        default:return UMK3_AI_INVALID;
        }
        entry=node[result?2:3];
    }
    return entry>=UMK3_CP_RETURN?entry&127:UMK3_AI_INVALID;
}
