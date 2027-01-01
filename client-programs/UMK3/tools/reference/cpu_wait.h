/* GPL-3.0-or-later. Admitted human reaction action classes for MKDRONE. */
#ifndef UMK3_CPU_WAIT_H
#define UMK3_CPU_WAIT_H
#include <stdint.h>
enum { UMK3_CPU_NOT_REACTING,UMK3_CPU_REACTING,UMK3_CPU_REACTION_UNKNOWN };
/* Zero-based native reaction kind. Unknown is not a false predicate: the
 * hardware binding must retain an explicit unsupported handoff. */
uint8_t umk3_cpu_reaction_class(uint8_t kind);
#endif
