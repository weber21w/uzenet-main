/* GPL-3.0-or-later. Ground hit actions; flight/getup/corner transfers separate. */
#include "cpu_wait.h"
uint8_t umk3_cpu_reaction_class(uint8_t kind){
    if(kind<4)return kind<2?UMK3_CPU_REACTING:UMK3_CPU_NOT_REACTING;
    return (kind>=5&&kind<=7)||kind==9?UMK3_CPU_REACTING:UMK3_CPU_REACTION_UNKNOWN;
}
