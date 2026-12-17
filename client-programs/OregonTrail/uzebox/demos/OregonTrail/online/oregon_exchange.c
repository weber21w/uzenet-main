#include "oregon_exchange.h"
#include <string.h>
OregonExchange oregon_exchange={.phase=OT_EX_DONE};
static uint8_t valid(const OregonExchange *x,const OregonPartyState *p){
    if(!x->id || !x->peer || x->peer==65535u || x->give>=7 || x->take>=7 || x->give==x->take ||
       !x->give_count || !x->take_count || p->phase!=OREGON_PHASE_TRAIL)return 0;
    uint16_t old=p->items[x->take];
    if(x->take_count>65535u-old)return 0;
    uint16_t total=old+x->take_count;
    if((x->take==6 && total>2000u) ||
       (x->take>=3 && x->take<=5 && total>3u) ||
       (x->take==0 && ((uint32_t)total*2u+!!(p->simulation_flags&OREGON_OX_HALF)>40u)))return 0;
    return p->items[x->give]>=x->give_count;
}
__attribute__((noinline)) uint8_t OregonExchangeConfirm(OregonExchange *x,OregonPartyState *p){
    if(x->phase!=OT_EX_REVIEW || !valid(x,p))return 0;
    x->before_give=p->items[x->give];x->before_take=p->items[x->take];
    x->phase=OT_EX_CONFIRMED;
    if(OregonExchangeSave(x,p))return 1;
    x->phase=OT_EX_REVIEW;return 0;
}
__attribute__((noinline)) uint8_t OregonExchangeDecision(OregonExchange *x,OregonPartyState *p,uint8_t decision){
    if(x->phase==OT_EX_DONE)return 1;
    if(x->phase!=OT_EX_CONFIRMED && x->phase!=OT_EX_APPLIED)return 0;
    if(decision==0)return 0; /* Pending: neither inventory may change. */
    if(decision==2){
        /* A committed exchange can never subsequently become aborted. */
        if(x->phase==OT_EX_APPLIED)return 0;
        if(!OregonExchangeClear())return 0;
        x->phase=OT_EX_DONE;return 1;
    }
    if(decision!=1)return 0;
    if(x->phase==OT_EX_APPLIED)return 1; /* Duplicate commit, no second delta. */
    if(p->items[x->give]!=x->before_give || p->items[x->take]!=x->before_take || !valid(x,p))return 0;
    /* Persist the post-state before exposing it to gameplay or acknowledging.
     * The caller must keep the party frozen until receipt is acknowledged and
     * both journal slots have been invalidated successfully. */
    /* The modal owns inventory here. Network IRQs never read inventories and
     * normal gameplay stays locked until receipt/clear completes. Restore the
     * pre-state on any write/verification failure. */
    uint8_t flags=p->simulation_flags;
    p->items[x->give]=x->before_give-x->give_count;
    p->items[x->take]=x->before_take+x->take_count;
    p->simulation_flags&=(uint8_t)~OREGON_FACTORS_READY;
    x->phase=OT_EX_APPLIED;
    if(!OregonExchangeSave(x,p)){
        p->items[x->give]=x->before_give;p->items[x->take]=x->before_take;
        p->simulation_flags=flags;x->phase=OT_EX_CONFIRMED;return 0;
    }
    return 1;
}
