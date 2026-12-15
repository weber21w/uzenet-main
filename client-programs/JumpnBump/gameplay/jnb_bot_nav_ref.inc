/* Scalar oracle for the maintained assembly route policy, not production C. */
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
    if(!(timer&127))goto plan;
run:
    {
        uint8_t point=stored&31;
        if(point==31){
            const player_t *r=&player[(stored>>5)&3];
            if(r->state&STATE_DEAD)goto plan;
            committed=!fresh;
            dx=(uint8_t)((r->x>>9)-x);
            goal_y=(uint8_t)y;
        }else{
            if(point>=JNB_NAV_COUNT)goto plan;
            dx=(uint8_t)(pgm_read_byte(&jnb_nav_points[point][0])-x);
            const uint8_t py=pgm_read_byte(&jnb_nav_points[point][1]);
            goal_y=py&127;
            if(!fresh){
                if((p->state&STATE_IN_WATER) && !(timer&128))goto plan_ready;
                if((uint8_t)(dx+1)<3){
                    if(py&128){
                        if((p->state&STATE_IN_WATER) && (uint8_t)((py&127)-y+2)<5)goto plan;
                    }else if(py==(uint8_t)y)goto plan_ready;
                }
            }
        }
        uint8_t pad=((int8_t)dx>0?BTN_RIGHT:(int8_t)dx<0?BTN_LEFT:goal_y!=(uint8_t)y?(p->pad&192):0)|(timer&128?BTN_UP:0);
        if(committed)pad=(p->pad&192)|(timer&128?BTN_UP:0);
        if((p->pad&pad&192) && !p->x_add &&
           (p->state&STATE_GROUNDED))pad|=BTN_UP;
        return pad;
    }
plan:
    if(!(p->state&(STATE_GROUNDED|STATE_IN_WATER)))return p->pad;
plan_ready:
    {
        uint8_t sample=JnbBotRandom(),rival=sample&3,tries=4;
        for(;;){
            if(rival!=idx && (player_enabled&(1u<<rival)) && !(player[rival].state&STATE_DEAD) &&
               ((teams>>(rival*2))&3)!=((teams>>(idx*2))&3))break;
            rival=(rival+1)&3;
            if(!--tries){rival=idx;break;}
        }
        const uint8_t preference=(sample&128)|(rival<<5);
        uint8_t goal=rival==idx?31:nav_nearest((int8_t)(player[rival].x>>9),(int8_t)(player[rival].y>>9));
        const uint8_t source=nav_nearest(x,y);
        if(goal==31){
            goal=bot_seed&31;if(goal>=JNB_NAV_COUNT)goal-=JNB_NAV_COUNT;
            if(goal==source){if(++goal==JNB_NAV_COUNT)goal=0;}
        }
        if((uint8_t)(pgm_read_byte(&jnb_nav_points[source][0])-x+1)>=3){
            stored=source|preference;timer=(96+((bot_seed>>8)&31))|
                (pgm_read_byte(&jnb_nav_points[source][1])!=(uint8_t)y?128:0);
        }else if(goal==source){
            uint8_t sample=bot_seed>>8;
            if(!(sample&64))sample&=127;
            stored=31|preference;timer=16+(sample&143);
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
