/* GPL-3.0-or-later. Resumable d_stalk_a11/d_run_a11 control flow. */
#ifndef UMK3_CPU_MOVE_H
#define UMK3_CPU_MOVE_H
#include <stdint.h>
enum Umk3MoveEvent {
    UMK3_MOVE_DONE,UMK3_MOVE_FACE,UMK3_MOVE_WALK_SETUP,UMK3_MOVE_RUN_SETUP,
    UMK3_MOVE_FACING,UMK3_MOVE_SLEEP,UMK3_MOVE_TURBO,UMK3_MOVE_WINNER,
    UMK3_MOVE_ANIMATE,UMK3_MOVE_BEWARE,UMK3_MOVE_DISTANCE,UMK3_MOVE_STOP,
    UMK3_MOVE_RETURN_ZERO,UMK3_MOVE_TURN,UMK3_MOVE_TRANSFER
};
typedef struct {uint16_t remaining,threshold;uint8_t running,event;} Umk3CpuMove;
/* Start the native positive-time helper. Caller binds requested events to the
 * existing engine. SLEEP yields exactly one field; other events do not yield.
 * Invalid zero durations terminate without starting a movement process. */
uint8_t umk3_cpu_move_begin(Umk3CpuMove *,uint16_t,uint16_t,uint8_t);
/* Acknowledge current event and request the next. result is used for FACING
 * (nonzero means facing) and WINNER/BEWARE (nonzero means process transfer).
 * Distance is read only after BEWARE completes; it is the native integer-root
 * separation. On completion STOP precedes the source's constant zero-set return.
 */
uint8_t umk3_cpu_move_next(Umk3CpuMove *,uint8_t result,uint16_t distance);
#endif
