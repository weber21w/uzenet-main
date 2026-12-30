/* Ordinary arcade contact begin/tick state. Animation and physics ownership
 * stay with their callers: a held command does not freeze the whole actor.
 * Counter truncation and interval-backup selection are compiled from native
 * float values into the animation data, keeping float code out of the AVR.
 */
#ifndef PRIMAL_CONTACT_CLOCK_H
#define PRIMAL_CONTACT_CLOCK_H
#include <stdint.h>
typedef struct {uint8_t hold,window,backup,primary;} PrimalContactClock;
enum {PRIMAL_CLOCK_ZERO=1};
enum {PRIMAL_CLOCK_RESTORE=1,PRIMAL_CLOCK_CLAMP=2,PRIMAL_CLOCK_RESUME=4,PRIMAL_CLOCK_ABORT=8};
static inline void PrimalContactBegin(PrimalContactClock *c,uint8_t primary,uint8_t counter,uint8_t backup){
    c->primary=primary;c->backup=backup;c->hold=counter<7?7:counter;
    /* A second contact preserves a window that is already open. */
}
static inline uint8_t PrimalContactTick(PrimalContactClock *c,uint8_t primary,uint8_t interval_flags){
    if(primary!=c->primary||primary==255){
        uint8_t action=PRIMAL_CLOCK_ABORT;
        if(c->hold){
            if(interval_flags&PRIMAL_CLOCK_ZERO){
                action|=PRIMAL_CLOCK_RESTORE;
                if(!c->backup||c->backup>10)action|=PRIMAL_CLOCK_CLAMP;
            }
        }
        c->hold=c->window=0;return action;
    }
    if(c->window)c->window--;
    if(c->hold&&!--c->hold){
        c->window=10;
        return PRIMAL_CLOCK_RESUME|((interval_flags&PRIMAL_CLOCK_ZERO)?PRIMAL_CLOCK_RESTORE:0);
    }
    return 0;
}
#endif
