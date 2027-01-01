/* GPL-3.0-or-later. Queries occur when requested, including after backup. */
#include "cpu_entry.h"
uint8_t umk3_cpu_entry_next(uint8_t event,uint8_t result){
    switch(event){
    case UMK3_ENTRY_NORMAL:return UMK3_ENTRY_WINNER;
    case UMK3_ENTRY_WINNER:case UMK3_ENTRY_BEWARE:case UMK3_ENTRY_BOSS:
        return result?UMK3_ENTRY_DONE:event+1;
    case UMK3_ENTRY_STANCE:return UMK3_ENTRY_FACING;
    case UMK3_ENTRY_FACING:return result?UMK3_ENTRY_BOSS:UMK3_ENTRY_TURN;
    case UMK3_ENTRY_SHORT:return result?UMK3_ENTRY_BACKUP:UMK3_ENTRY_HANGOUT_CHECK;
    case UMK3_ENTRY_BACKUP:return result?UMK3_ENTRY_DONE:UMK3_ENTRY_HANGOUT_CHECK;
    case UMK3_ENTRY_HANGOUT_CHECK:return result?UMK3_ENTRY_HANGOUT:UMK3_ENTRY_REACTING;
    case UMK3_ENTRY_REACTING:return result?UMK3_ENTRY_WAIT:UMK3_ENTRY_ATTACK;
    default:return UMK3_ENTRY_DONE;
    }
}
uint8_t umk3_cpu_hangout_check(Umk3Random *rng,uint8_t difficulty,uint8_t remaining){
    return difficulty<=4&&remaining&&umk3_randper(rng,200);
}
uint8_t umk3_cpu_hangout_duration(Umk3Random *rng){return 47+umk3_randu(rng,128);}
