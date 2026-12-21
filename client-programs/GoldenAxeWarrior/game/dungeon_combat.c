#include "dungeon_combat.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
#include "default/.build/dungeon_geometry_meta.h"
static uint8_t geometry_facts;
static uint8_t random_byte(Game *g){g->random=(uint8_t)(g->random*109+89);return g->random;}
static int16_t absolute(int16_t n){return n<0?-n:n;}
static void target(const Game *g,const Enemy *e,int16_t *x,int16_t *y){
    *x=g->x;*y=g->y;
    if(g->net_mode==1&&g->peer_room==g->room&&!(g->peer_pose&128)&&(!g->health||absolute(e->x-g->peer_x)+absolute(e->y-g->peer_y)<absolute(e->x-*x)+absolute(e->y-*y))){*x=g->peer_x;*y=g->peer_y;}
}
static uint8_t clear(const Game *g,const Enemy *e,uint8_t d){
    int16_t x=e->x,y=e->y;
    if(d==0){if(y<25)return 0;y-=16;x-=8;}
    if(d==1){if(y>=152)return 0;x-=8;}
    if(d==2){if(x<17)return 0;x-=16;y-=8;}
    if(d==3){if(x>=232)return 0;x+=8;y-=8;}
    return !game_enemy_solid(g->room,x>>3,y>>3)&&(d>=2||!game_enemy_solid(g->room,(x>>3)+1,y>>3));
}
static void step(Game *g,uint8_t slot,uint8_t mode,uint8_t phase){
    Enemy *e=g->enemies+slot;uint8_t negative=e->direction==0||e->direction==2,speed=e->kind==95?2:1;
    if(negative?phase<speed:phase>=4-speed){
        if(e->direction<2)e->y+=negative?-1:1;else e->x+=negative?-1:1;
    }
    phase=(phase+(negative?4-speed:speed))&3;
    g->enemy_state[slot]=mode|(phase<<4);--e->decision;
}
void dungeon_guard_update(Game *g,uint8_t slot){
    Enemy *e=g->enemies+slot;uint8_t state=g->enemy_state[slot],mode=state&15;
    /* Original bank 2:9843..98F8. Type 67 walks quarter-pixel, 32-field
     * segments, chooses headings and optionally steers toward the player,
     * and never fires (the related source types 68/69 can fire). */
    if(e->decision){step(g,slot,mode,state>>4);return;}
    if(mode==ENEMY_CHOOSE){
        uint8_t d=random_byte(g)&3;
        if(!clear(g,e,d))return;
        e->direction=d;mode=ENEMY_WALK;
    }else if(mode==ENEMY_WALK){
        if(!clear(g,e,e->direction)){g->enemy_state[slot]=ENEMY_CHOOSE;return;}
        if((random_byte(g)&15)<4){g->enemy_state[slot]=ENEMY_CHOOSE;return;}
        int16_t x,y;target(g,e,&x,&y);
        uint8_t d=e->direction;
        if(absolute(e->x-x)>absolute(e->y-y))d=x<e->x?2:3;
        else if(absolute(e->x-x)<absolute(e->y-y))d=y<e->y?0:1;
        if(clear(g,e,d))e->direction=d;
        mode=ENEMY_RECOVER;
    }else if(mode==ENEMY_RECOVER){
        if(clear(g,e,e->direction))random_byte(g);
        g->enemy_state[slot]=ENEMY_CHOOSE;return;
    }else{
        g->enemy_state[slot]=ENEMY_CHOOSE;return;
    }
    e->decision=32;step(g,slot,mode,0);
}
/* Source fixed-bank 4D38..4F43. A bat chooses among eight velocity headings,
 * changes leg every eight updates, slows its wings and rests before relaunch.
 * The heading occupies bits 4..6; the low nibble is walk/slow/rest. */
static const uint8_t bat_turns[] PROGMEM={0,0,6,4,1,1,5,7,2,2,5,6,3,3,4,7,4,4,0,3,5,5,2,1,6,6,0,2,7,7,1,3};
static const int8_t bat_dx[] PROGMEM={0,0,-1,1,1,-1,-1,1};
static const int8_t bat_dy[] PROGMEM={-1,1,0,0,-1,1,-1,1};
static const uint8_t bat_face[] PROGMEM={0,1,2,3,3,2,2,3};
void dungeon_bat_update(Game *g,uint8_t slot){
    Enemy *e=g->enemies+slot;uint8_t state=g->enemy_state[slot],mode=state&15,heading=state>>4;
    if(mode==ENEMY_WINDUP||mode==ENEMY_RECOVER){
        if(e->decision)--e->decision;
        if(!e->decision){if(mode==ENEMY_WINDUP){g->enemy_state[slot]=ENEMY_RECOVER|(heading<<4);e->decision=64;}else g->enemy_state[slot]=ENEMY_CHOOSE|(heading<<4);}
        return;
    }
    if(mode==ENEMY_CHOOSE){e->decision=160;mode=ENEMY_WALK;}
    if(!(e->decision&7)){
        if(!e->decision){
            if(random_byte(g)<8){e->decision=96;g->enemy_state[slot]=ENEMY_WINDUP|(heading<<4);return;}
            e->decision=160;
        }
        uint8_t r=random_byte(g);
        if(r<32){int16_t x,y;target(g,e,&x,&y);heading=x>=e->x?(y<e->y?4:7):(y<e->y?6:5);}
        else heading=pgm_read_byte(bat_turns+heading*4+(r&3));
        if(heading==0&&e->y<48)heading=1;
        else if(heading==1&&e->y>=112)heading=0;
        else if(heading==2&&e->x<80)heading=3;
        else if(heading==3&&e->x>=176)heading=2;
        else if(heading==4&&(e->x>=176||e->y<48))heading=5;
        else if(heading==5&&(e->x<80||e->y>=112))heading=4;
        else if(heading==6&&(e->x<80||e->y<48))heading=7;
        else if(heading==7&&(e->x>=176||e->y>=112))heading=6;
    }
    e->x+=(int8_t)pgm_read_byte(bat_dx+heading);e->y+=(int8_t)pgm_read_byte(bat_dy+heading);
    e->direction=pgm_read_byte(bat_face+heading);--e->decision;g->enemy_state[slot]=mode|(heading<<4);
}
void dungeon_bizarrian_update(Game *g,uint8_t slot){
    Enemy *e=g->enemies+slot;uint8_t state=g->enemy_state[slot],mode=state&15;
    /* Bank 2:A566..A6C6: half-pixel legs; proximity windup then reverse.
     * Native windup restarts its animation clock for a fixed 33 fields. */
    if(mode==ENEMY_RECOVER){
        if(e->decision){--e->decision;return;}
        e->direction^=1;g->enemy_state[slot]=ENEMY_CHOOSE;return;
    }
    if(e->decision){step(g,slot,mode,state>>4);return;}
    if(mode==ENEMY_CHOOSE){
        uint8_t d=random_byte(g)&3;if(!clear(g,e,d))return;e->direction=d;
    }else if(mode==ENEMY_WALK){
        if(!clear(g,e,e->direction)){g->enemy_state[slot]=ENEMY_CHOOSE;return;}
        if((random_byte(g)&15)<6){g->enemy_state[slot]=ENEMY_WINDUP;return;}
        int16_t x,y;target(g,e,&x,&y);
        if(absolute(e->x-x)>=24){g->enemy_state[slot]=ENEMY_CHOOSE;return;}
        if(absolute(e->y-y)>=24){g->enemy_state[slot]=ENEMY_WINDUP;return;}
        g->enemy_state[slot]=ENEMY_RECOVER;e->decision=32;return;
    }
    e->decision=16;step(g,slot,ENEMY_WALK,0);
}
uint8_t dungeon_key_receipt(uint8_t room){return room==15?DUNGEON_KEY_229:room==12?DUNGEON_KEY_197:room==3?DUNGEON_KEY_147:0;}
void dungeon_geometry_sync(const Game *g){geometry_facts=g->quests&(DUNGEON_GATE_164|DUNGEON_BRIDGE_181);}
static uint8_t geometry_mask(uint8_t room){return room==5?DUNGEON_GATE_164:room==9?DUNGEON_BRIDGE_181:0;}
int8_t dungeon_collision(uint8_t room,int16_t x,int16_t y){
    if(!(geometry_facts&geometry_mask(room))||x<0||x>=32||y<0||y>=20)return -1;
    uint16_t position=y*32+x;
    for(uint8_t i=0;i<DUNGEON_PATCH_COUNT;i++)if(room==pgm_read_byte(dungeon_patch_rooms+i)&&(geometry_facts&pgm_read_byte(dungeon_patch_bits+i))&&position==pgm_read_word(dungeon_patch_positions+i))return pgm_read_byte(dungeon_patch_solid+i);
    return -1;
}
uint8_t dungeon_map_tile(const Game *g,uint16_t position,uint8_t original){
    if(g->quests&geometry_mask(g->room))for(uint8_t i=0;i<DUNGEON_PATCH_COUNT;i++)if(g->room==pgm_read_byte(dungeon_patch_rooms+i)&&(g->quests&pgm_read_byte(dungeon_patch_bits+i))&&position==pgm_read_word(dungeon_patch_positions+i))return pgm_read_byte(dungeon_patch_tiles+i);
    return original;
}
void dungeon_room_update(Game *g){
    if(g->net_mode==2)return;
    uint8_t receipt=dungeon_key_receipt(g->room),mask=g->room==3||g->room==5?7:31;
    if((!receipt&&g->room!=5&&g->room!=9)||(game_defeated(g,g->room)&mask)!=mask)return;
    for(uint8_t i=0;i<(mask==7?3:5);i++)if(g->enemies[i].hp||g->enemy_state[i]==ENEMY_DYING)return;
    if(g->room==5){dungeon_merge_quests(g,DUNGEON_GATE_164);return;}
    if(g->room==9){dungeon_merge_quests(g,DUNGEON_BRIDGE_181);return;}
    if(g->quests&receipt)return;
    Enemy *e=g->enemies+6;
    if(!e->drop){*e=(Enemy){.x=128,.y=96,.drop=LOOT_KEY,.stun=1,.decision=104};g->enemy_state[6]=ENEMY_CHOOSE;++g->generation[6];}
}
void dungeon_merge_quests(Game *g,uint16_t incoming){
    /* Scripted quest rewards are shared; ordinary random keys remain personal.
     * Both reliable battle ACKs and replaceable LIVE facts use this receipt. */
    incoming&=DUNGEON_QUEST_MASK;
    uint16_t added=incoming&~g->quests;
    for(uint8_t mask=1;mask<=DUNGEON_KEY_147;mask<<=1)if(added&mask)game_award(g,LOOT_KEY);
    if(added&(DUNGEON_GATE_164|DUNGEON_BRIDGE_181))g->room_changed=1;
    g->quests|=incoming;
    dungeon_geometry_sync(g);
}
