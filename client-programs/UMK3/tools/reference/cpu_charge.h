/* GPL-3.0-or-later. Pure q_is_kano_charging predicate after pad/stamp binding. */
#ifndef UMK3_CPU_CHARGE_H
#define UMK3_CPU_CHARGE_H
#include <stdint.h>
/* The current actor selects the held low-kick button. The opponent selects
   the elapsed low-kick-close timestamp. This asymmetry is original behavior. */
uint8_t umk3_cpu_kano_charging(uint8_t opponent_is_kano,uint8_t own_low_kick,
                              uint16_t opponent_low_kick_age);
#endif
