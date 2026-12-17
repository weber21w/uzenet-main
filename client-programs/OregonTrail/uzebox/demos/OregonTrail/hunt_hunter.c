/* LC EB5C-ED1D: input, gradual turns, walking clock and inclusive collision. */
#include "hunt_hunter.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
static const uint8_t keys[8] PROGMEM={';','P','O','I','K',',','.','/'};
static const int8_t dx[8] PROGMEM={2,2,0,-2,-2,-2,0,2};
static const int8_t dy[8] PROGMEM={0,-1,-1,-1,0,1,1,1};
void OregonHuntHunterInitialize(OregonHuntHunter *h,const OregonHuntField *f){
    h->x=f->hunter_x;h->y=f->hunter_y;h->aim=f->aim;
    /* E56C deliberately retains EE06/EE07/EE09 between hunts. The original
     * LC image starts with period1; its first stopped movement tick sets8. */
    h->walking=0;
    h->poll_count=3;h->move_count=8;h->phase=0;h->escape=0;h->paused=0;
}
static uint8_t input(OregonHuntHunter *h,uint8_t key){
    if(!key)return 0;
    if(key>='a' && key<'{')key-=32;
    if(key==27){
        /* ROR EDF8 after CMP #1B. An intervening non-Escape key shifts
         * the confirmation history right instead of accepting one Escape. */
        h->escape=(h->escape>>1)|128u;
        return (h->escape&64u)?HUNT_INPUT_ABORT:0;
    }
    h->escape>>=1;
    if(key==' ')return HUNT_INPUT_FIRE;
    if(key==13){
        h->walking^=1;
        if(!h->walking){h->phase=0;h->period=8;}
    }else if(key==8 || key==11){h->turns=1;h->turn=1;}
    else if(key==21 || key==10){h->turns=1;h->turn=-1;}
    else if(key==16)h->paused=1;
    else for(uint8_t i=0;i<8;i++)if(key==pgm_read_byte(&keys[i])){
        int8_t difference=(int8_t)i-h->aim;
        h->turn=difference<0?-1:1;h->turns=difference<0?-difference:difference;
        if(!difference){
            h->turn=0;
            if(h->walking){h->period-=2;if(h->period<=4)h->period=4;}
        }else if(h->turns>=5){h->turns=8-h->turns;h->turn=-h->turn;}
        break;
    }
    return 0;
}
uint8_t OregonHuntHunterTick(OregonHuntHunter *h,uint8_t key,OregonHuntBlocked blocked){
    uint8_t action=0;
    if(h->paused){
        if(!key)return 0;
        h->paused=0;action=input(h,key);
    }else if(!--h->poll_count){
        action=input(h,key);
        if(h->paused)return action;
    }
    if(action&HUNT_INPUT_ABORT)return action;
    if(h->paused)return action;
    if(!h->poll_count){
        if(h->turns){h->aim=(h->aim+h->turn)&7u;h->turns--;}
        h->poll_count=3;
    }
    if(!--h->move_count){
        h->move_count=h->period;
        if(h->walking){
            h->phase=(h->phase+1u)&3u;
            int16_t x=h->x+(int8_t)pgm_read_byte(&dx[h->aim]);
            int16_t y=h->y+(int8_t)pgm_read_byte(&dy[h->aim]);
            OregonHuntBox box={x,y,x+20,y+27};
            if(x>=0 && y>=0 && box.x2<280 && box.y2<192 && !blocked(&box)){
                h->x=x;h->y=(uint8_t)y;return action;
            }
        }
        h->walking=0;h->phase=0;h->period=8;h->move_count=8;
    }
    return action;
}
