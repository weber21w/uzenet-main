/* Scalar oracle for the maintained assembly casual human-like route policy. */
#include "jnb_bot_routes.h"
static uint8_t nav_nearest(int8_t x,int8_t y){
    uint8_t best=255,id=0;
    for(uint8_t i=0;i<JNB_NAV_COUNT;i++){
        int8_t dx=(int8_t)(pgm_read_byte(&jnb_nav_points[i][0])-x);
        int8_t dy=(int8_t)((pgm_read_byte(&jnb_nav_points[i][1])&127)-y);
        uint8_t d=(uint8_t)((dx<0?-dx:dx)+4*(dy<0?-dy:dy));
        if(d<best){best=d;id=i;}
    }
    return id;
}
static uint8_t nav_reference(uint8_t idx){
    const player_t *p=&player[idx];
    const int8_t x=(int8_t)(p->x>>9),y=(int8_t)(p->y>>9);
    uint8_t timer=bot_roam[idx],stored=bot_dist[idx],dx,goal_y,fresh=0,committed=0;
    /* Casual mid-air awareness: air-stomp homing, ~50% stomp-dodge, combat short-hop. */
    if(!(p->state&(STATE_GROUNDED|STATE_IN_WATER))){
        uint8_t riv=(stored>>5)&3;
        if(riv!=idx && !(player[riv].state&STATE_DEAD)){
            int8_t rdx=(int8_t)((player[riv].x>>9)-x);
            int8_t rdy=(int8_t)((player[riv].y>>9)-y);
            if(rdy>0 && rdy<=5 && (uint8_t)(rdx+4)<9)
                return rdx>0?BTN_RIGHT:rdx<0?BTN_LEFT:0;
            if(rdy<0 && rdy>=-4 && (uint8_t)(rdx+3)<7 && (bot_seed&128))
                return rdx>0?BTN_LEFT:BTN_RIGHT;
        }
        if((stored&31)==31 && (p->pad&BTN_UP) && p->y_add<0 && (bot_seed&64))
            return p->pad&(uint8_t)~BTN_UP;
        return p->pad;
    }
    if(!(timer&127))goto plan_ready;
run:
    {
        uint8_t point=stored&31;
        if(point==31){
            const player_t *r=&player[(stored>>5)&3];
            if(r->state&STATE_DEAD)goto plan_ready;
            int8_t rdx=(int8_t)((r->x>>9)-x);
            int8_t rdy=(int8_t)((r->y>>9)-y);
            if(rdy<0 && rdy>=-4 && (uint8_t)(rdx+3)<7 && (bot_seed&128))
                return rdx>0?BTN_LEFT:BTN_RIGHT;
            committed=!fresh;
            dx=(uint8_t)rdx;
            goal_y=(uint8_t)y;
            if(fresh && !(bot_seed&0x0700u))return 0;
            if(fresh && (rdy<0 || ((uint8_t)(rdx+3)<7 && (bot_seed&0x4000u)))){
                timer|=128;bot_roam[idx]=timer;
            }
        }else{
            if(point>=JNB_NAV_COUNT)goto plan_ready;
            dx=(uint8_t)(pgm_read_byte(&jnb_nav_points[point][0])-x);
            const uint8_t py=pgm_read_byte(&jnb_nav_points[point][1]);
            goal_y=py&127;
            if(!fresh){
                if((p->state&STATE_IN_WATER) && !(timer&128))goto plan_ready;
                if((uint8_t)(dx+1)<3){
                    if(py&128){
                        if((p->state&STATE_IN_WATER) && (uint8_t)((py&127)-y+2)<5)goto plan_ready;
                    }else if(py==(uint8_t)y)goto plan_ready;
                }
            }
        }
        uint8_t pad=((int8_t)dx>0?BTN_RIGHT:(int8_t)dx<0?BTN_LEFT:goal_y!=(uint8_t)y?(p->pad&192):0);
        if(committed)pad=(p->pad&192);
        if((timer&128) && (point==31 || (int8_t)goal_y<y || (p->state&STATE_IN_WATER) ||
           ((uint8_t)(dx+2)<5 && (p->state&STATE_GROUNDED))))pad|=BTN_UP;
        if((p->pad&pad&192) && !p->x_add &&
           (p->state&STATE_GROUNDED))pad|=BTN_UP;
        return pad;
    }
plan_ready:
    {
        uint8_t sample=JnbBotRandom(),rival=sample&3,tries=4;
        uint8_t close_riv=idx,best_d=13;
        if(sample&3){
            for(uint8_t k=0;k<4;k++){
                if(k==idx || !(player_enabled&(1u<<k)) || (player[k].state&STATE_DEAD) ||
                   ((teams>>(k*2))&3)==((teams>>(idx*2))&3))continue;
                int8_t ddx=(int8_t)((player[k].x>>9)-x);if(ddx<0)ddx=(int8_t)-ddx;
                int8_t ddy=(int8_t)((player[k].y>>9)-y);if(ddy<0)ddy=(int8_t)-ddy;
                uint8_t d=(uint8_t)(ddx+(ddy<<1));
                if(d<best_d){best_d=d;close_riv=k;}
            }
        }
        if(close_riv!=idx){
            rival=close_riv;
        }else{
            for(;;){
                if(rival!=idx && (player_enabled&(1u<<rival)) && !(player[rival].state&STATE_DEAD) &&
                   ((teams>>(rival*2))&3)!=((teams>>(idx*2))&3))break;
                rival=(rival+1)&3;
                if(!--tries){rival=idx;break;}
            }
        }
        const uint8_t preference=(sample&128)|(rival<<5);
        uint8_t goal=(rival==idx || (sample&0x70)==0x70)?31:
                     nav_nearest((int8_t)(player[rival].x>>9),(int8_t)(player[rival].y>>9));
        const uint8_t source=nav_nearest(x,y);
        if(goal==31){
            goal=bot_seed&31;if(goal>=JNB_NAV_COUNT)goal-=JNB_NAV_COUNT;
            if(goal==source){if(++goal==JNB_NAV_COUNT)goal=0;}
        }
        if((uint8_t)(pgm_read_byte(&jnb_nav_points[source][0])-x+1)>=3){
            stored=source|preference;timer=(96+((bot_seed>>8)&31))|
                (pgm_read_byte(&jnb_nav_points[source][1])!=(uint8_t)y?128:0);
        }else if(goal==source){
            uint8_t s2=bot_seed>>8;
            if(!(s2&64))s2&=127;
            stored=31|preference;timer=16+(s2&143);
        }else{
            const uint16_t bit=((uint16_t)source*JNB_NAV_COUNT+goal)*3;
            uint8_t choice=(uint8_t)(pgm_read_word(jnb_nav_routes+(bit>>3))>>(bit&7));
            if((preference&128) && (choice&4))++choice;
            const uint8_t edge=pgm_read_byte(&jnb_nav_edges[source][choice&3]);
            stored=(edge&31)|preference;timer=(96+((bot_seed>>8)&31))|(edge&128);
        }
        bot_dist[idx]=stored;bot_roam[idx]=timer;
        fresh=1;
    }
    goto run;
}
