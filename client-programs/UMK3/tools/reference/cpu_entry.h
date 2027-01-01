/* GPL-3.0-or-later. Ordered MKDRONE drone_entry continuation. */
#ifndef UMK3_CPU_ENTRY_H
#define UMK3_CPU_ENTRY_H
#include "cpu_random.h"
enum Umk3EntryEvent {
    UMK3_ENTRY_DONE,UMK3_ENTRY_NORMAL,UMK3_ENTRY_WINNER,UMK3_ENTRY_BEWARE,
    UMK3_ENTRY_STANCE,UMK3_ENTRY_FACING,UMK3_ENTRY_BOSS,UMK3_ENTRY_SHORT,
    UMK3_ENTRY_BACKUP,UMK3_ENTRY_HANGOUT_CHECK,UMK3_ENTRY_REACTING,
    UMK3_ENTRY_ATTACK,UMK3_ENTRY_TURN,UMK3_ENTRY_HANGOUT,UMK3_ENTRY_WAIT
};
/* Result is a query result for FACING/SHORT/HANGOUT_CHECK/REACTING;
   WINNER/BEWARE/BOSS/BACKUP use nonzero for a non-returning transfer.
   A yielding BACKUP resumes this same continuation, without a new entry.
   Terminal events ATTACK/TURN/HANGOUT/WAIT transfer to that process. */
uint8_t umk3_cpu_entry_next(uint8_t event,uint8_t result);
uint8_t umk3_cpu_hangout_check(Umk3Random *,uint8_t difficulty,uint8_t remaining);
uint8_t umk3_cpu_hangout_duration(Umk3Random *);
#endif
