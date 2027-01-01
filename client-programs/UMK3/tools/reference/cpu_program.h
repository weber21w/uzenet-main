/* GPL-3.0-or-later. Source-native AI decisions stored as four-byte nodes. */
#ifndef UMK3_CPU_PROGRAM_H
#define UMK3_CPU_PROGRAM_H
#include "cpu_attack.h"
enum Umk3CpuProgramOp {
    UMK3_CP_DISTANCE=1,UMK3_CP_DIFFICULTY,UMK3_CP_CORNER,
    UMK3_CP_AIR,UMK3_CP_KANO,UMK3_CP_ZONE,UMK3_CP_TOWARDS,
    UMK3_CP_CHANCE,UMK3_CP_CHOOSE,UMK3_CP_SHORT,UMK3_CP_REMAINING
};
#define UMK3_CP_RETURN 128
/* Nodes: opcode, argument, true-target/count, false-target. A target with
   bit7 set returns the low7-bit source process entry. CHOOSE returns the
   raw action byte in its weighted menu. Queries do not sleep or run actions.
   Trusted generated programs must be acyclic, at most64 nodes deep, with
   byte-addressed tables. Remaining/short are only used by arrival entries. */
uint8_t umk3_cpu_program(Umk3Random *,const Umk3CpuAttackInput *,
                         const uint8_t *data,uint8_t entry,
                         uint16_t remaining,uint8_t short_query);
#endif
