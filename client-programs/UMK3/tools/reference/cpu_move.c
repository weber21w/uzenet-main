/* GPL-3.0-or-later. MKDRONE movement helpers as explicit continuation events.
 * No pad approximation, velocity assignment, scheduler or RNG call is hidden
 * here. Production must perform each event in order, including interruptible
 * winner/beware work and the run-only turbo reduction after sleeping.
 */
#include "cpu_move.h"
uint8_t umk3_cpu_move_begin(Umk3CpuMove *move,uint16_t fields,uint16_t threshold,uint8_t running){
    move->remaining=fields;move->threshold=threshold;move->running=!!running;
    move->event=fields?(running?UMK3_MOVE_RUN_SETUP:UMK3_MOVE_FACE):UMK3_MOVE_DONE;
    return move->event;
}
uint8_t umk3_cpu_move_next(Umk3CpuMove *move,uint8_t result,uint16_t distance){
    uint8_t next;
    switch(move->event){
    case UMK3_MOVE_FACE:next=UMK3_MOVE_WALK_SETUP;break;
    case UMK3_MOVE_WALK_SETUP:case UMK3_MOVE_RUN_SETUP:next=UMK3_MOVE_FACING;break;
    case UMK3_MOVE_FACING:next=result?UMK3_MOVE_SLEEP:UMK3_MOVE_TURN;break;
    case UMK3_MOVE_SLEEP:next=move->running?UMK3_MOVE_TURBO:UMK3_MOVE_WINNER;break;
    case UMK3_MOVE_TURBO:next=UMK3_MOVE_WINNER;break;
    case UMK3_MOVE_WINNER:next=result?UMK3_MOVE_TRANSFER:UMK3_MOVE_ANIMATE;break;
    case UMK3_MOVE_ANIMATE:next=UMK3_MOVE_BEWARE;break;
    case UMK3_MOVE_BEWARE:next=result?UMK3_MOVE_TRANSFER:UMK3_MOVE_DISTANCE;break;
    case UMK3_MOVE_DISTANCE:
        /* Arrival precedes decrement: a last-field arrival retains time=1,
           and initial proximity still requires the first full sleep. */
        if(distance<move->threshold)next=UMK3_MOVE_STOP;
        else next=--move->remaining?UMK3_MOVE_FACING:UMK3_MOVE_STOP;
        break;
    case UMK3_MOVE_STOP:next=UMK3_MOVE_RETURN_ZERO;break;
    case UMK3_MOVE_RETURN_ZERO:case UMK3_MOVE_TURN:case UMK3_MOVE_TRANSFER:
    default:next=UMK3_MOVE_DONE;break;
    }
    move->event=next;return next;
}
