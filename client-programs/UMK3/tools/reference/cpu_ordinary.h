/* GPL-3.0-or-later. Native initial dispatch for elbow, knee and slam. */
#ifndef UMK3_CPU_ORDINARY_H
#define UMK3_CPU_ORDINARY_H
#include "cpu_attack.h"
/* short_query is is_he_short(): verified current-actor height<87.
   This selects the first primitive, not its animation, scan or recovery. */
uint8_t umk3_cpu_ordinary(uint8_t action,uint8_t opponent_airborne,
                         uint8_t short_query,uint8_t opponent_boss);
#endif
