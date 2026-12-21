#include "core.h"
#include <string.h>
#ifdef GAW_DUNGEON_COMBAT
#include "dungeon_combat.h"
#endif

static int16_t absolute(int16_t x) { return x<0?-x:x; }
static int8_t dx(uint8_t d) { return d==2?-1:d==3?1:0; }
static int8_t dy(uint8_t d) { return d==0?-1:d==1?1:0; }
/* Source 2346..23CE and bank 2:8100: the attacking box's far edge
 * includes the receiver's near edge, but its near edge excludes the far
 * edge. Keep the resulting one-pixel asymmetry instead of abs(distance).
 * x/y are enemy anchor minus player anchor. */
static uint8_t body_contact(uint8_t kind,int16_t x,int16_t y) {
#ifdef GAW_DUNGEON_COMBAT
    if(kind==71)return x>=-15&&x<14&&y>=-7&&y<14;
#endif
    if(GAME_FLY(kind))return x>=-15&&x<14&&y>=-19&&y<10;
    return x>=-13&&x<13&&y>=-13&&y<(kind==38||kind==39?5:13);
}
static uint8_t shot_contact(int16_t x,int16_t y) {
    /* All five supported shots attack with source box 1. */
    return x>=-9&&x<9&&y>=-13&&y<5;
}
static uint8_t pickup_contact(uint8_t loot,int16_t x,int16_t y) {
    /* Horns and keys use box 2; larger rewards use box 5. */
    uint8_t width=loot==LOOT_HORN||loot==LOOT_HORNS||loot==LOOT_KEY?9:13;
    return x>=-(int16_t)width&&x<width&&y>=-13&&y<13;
}
static uint8_t axe_contact(uint8_t kind,uint8_t direction,uint8_t attack,int16_t x,int16_t y) {
    /* The extracted 24-field pose trace has box 10..13 only at fields
     * 3..9 (remaining counter 21..15). Recovery poses cannot hit. */
    int8_t left=-7,right=6,top=-15,bottom=-2;
    if(attack<15||attack>21)return 0;
    if(GAME_FLY(kind)){left=-8;right=8;top=-12;bottom=4;}
#ifdef GAW_DUNGEON_COMBAT
    else if(kind==71){left=-8;right=8;top=-16;bottom=-8;}
#endif
    else if(kind==LOOT_HORN||kind==LOOT_HORNS||kind==LOOT_KEY){left=-3;right=2;}
    if(direction==0)return x>-2-right&&x<=6-left&&y>-28-bottom&&y<=-12-top;
    if(direction==1)return x>-7-right&&x<=1-left&&y>-4-bottom&&y<=12-top;
    if(direction==2)return x>-20-right&&x<=-left&&y>-10-bottom&&y<=-2-top;
    return x>-1-right&&x<=19-left&&y>-10-bottom&&y<=-2-top;
}
void game_fly_init(Game *g,uint8_t slot){
    Enemy *e=g->enemies+slot;
    g->fly=(Fly){(uint16_t)e->x<<8,(uint16_t)e->y<<8,0,0,(uint8_t)(((slot+16)>>3)|((slot+16)<<5)),0};
}
void game_enemy_start(Game *g,uint8_t slot){
    Enemy *e=g->enemies+slot;
    g->enemy_state[slot]=!e->hp?ENEMY_CHOOSE:e->kind==58?ENEMY_LEAF_START:e->kind==46||e->kind==51?ENEMY_HIDDEN:ENEMY_APPEAR;
    if(g->enemy_state[slot]==ENEMY_APPEAR)e->decision=
#ifdef GAW_DUNGEON_COMBAT
        e->kind==67||e->kind==71||e->kind==95?30:
#endif
        GAME_APPEAR_FRAMES;
    if(g->enemy_state[slot]==ENEMY_LEAF_START)e->decision=GAME_LEAF_START_FRAMES;
    if(e->kind==39)g->can_split|=1<<slot;
    if(GAME_FLY(e->kind))game_fly_init(g,slot);
}
void game_title(Game *g,uint8_t has_save) {
    g->title=1;g->title_mode=g->menu=g->start_requested=0;g->has_save=has_save;
    g->paused=g->dialog=g->map_open=g->attack=g->attack_queued=0;
    g->previous=255;g->room_changed=1;
}
static void title_update(Game *g,uint8_t pressed) {
    if(pressed&ITEMS){if(g->title==2){g->title=1;g->menu=g->title_mode;}return;}
    if(pressed&(UP|DOWN)) {
        uint8_t count=g->title==1?2:3;
        do {
            if(pressed&UP)g->menu=g->menu?g->menu-1:count-1;
            else g->menu=(g->menu+1)%count;
        }while(g->title==2&&!g->has_save&&!g->menu);
    }
    if(!(pressed&(ATTACK|PAUSE)))return;
    if(g->title==1){g->title_mode=g->menu;g->title=2;g->menu=g->has_save?0:1;return;}
    if(g->menu==2){g->title=1;g->menu=g->title_mode;return;}
    g->start_requested=(g->menu?START_NEW:START_CONTINUE)|(g->title_mode?START_NETWORK:0);
    g->title=0;g->room_changed=1;
}
static void enter(Game *g) {
    uint8_t i;
    game_visit(g,g->room);g->can_split=0;
    memset(g->burned,0,sizeof g->burned);
    memset(&g->fly,0,sizeof g->fly);
    memset(g->statues,GAME_STATUES(g->room)?64:0,sizeof g->statues);g->statue_freeze=0;
    memset(g->generation,1,sizeof(g->generation));memset(g->shot_generation,0,sizeof(g->shot_generation));
    for(i=0;i<GAME_ENEMIES;i++) {
        g->enemy_state[i]=ENEMY_CHOOSE;
        memset(&g->enemies[i],0,sizeof(Enemy));
        if(!(game_defeated(g,g->room)&(1<<i))) game_spawn(g->room,i,&g->enemies[i]);
        game_enemy_start(g,i);
    }
    memset(g->projectiles,0,sizeof(g->projectiles));
    g->steps=0;g->attack=0;g->attack_queued=0;g->room_changed=1;
}
void game_reset(Game *g) {
    memset(g,0,sizeof(*g));
    g->room=
#ifdef GAW_DUNGEON_COMBAT
        14;
#else
        3;
#endif
    g->x=136;
#ifdef GAW_DUNGEON_COMBAT
    g->y=144;g->direction=0;
#else
    g->y=112;g->direction=1;
#endif
    g->health=g->mana=24;g->random=93;
    g->peer_room=255;enter(g);
}
void __attribute__((noinline)) game_retry(Game *g) {
    if(!g->net_mode){game_reset(g);return;}
    uint8_t defeated[GAME_DEFEATED_BYTES];
    uint64_t visited=g->visited;uint16_t quests=g->quests;
    memcpy(defeated,g->defeated,sizeof defeated);
    game_reset(g);
    memcpy(g->defeated,defeated,sizeof defeated);g->visited|=visited;g->quests=quests;
    /* net_mode stays zero so the live connection re-enters room ownership. */
    enter(g);
}
void game_checkpoint(Game *g) {
    g->room=g->checkpoint==2?35:2;g->x=g->checkpoint==2?104:136;g->y=80;g->direction=1;
    enter(g);
}
static uint8_t conversation(const Game *g) {
#ifdef GAW_DUNGEON_COMBAT
    (void)g;return 0;
#else
    if(g->direction!=0)return 0;
    if(g->room==6) {
        if(absolute(g->x-136)<9&&absolute(g->y-72)<9)return TALK_SAVE;
        if(absolute(g->x-216)<9&&absolute(g->y-88)<9)return TALK_INN;
        if(absolute(g->x-40)<9&&absolute(g->y-88)<9)return TALK_SHOP;
        if(absolute(g->x-104)<9&&absolute(g->y-88)<9)return TALK_NORTH;
        if(absolute(g->x-184)<9&&absolute(g->y-88)<9)return TALK_SALUM;
        if(absolute(g->x-88)<9&&absolute(g->y-72)<9)return TALK_CRYSTALS;
    }
    if(g->room==GAME_NORTH_HOUSE&&absolute(g->y-72)<9){
        if(absolute(g->x-152)<9)return TALK_SHOP;
        if(absolute(g->x-184)<9)return TALK_SAVE;
        if(absolute(g->x-216)<9)return TALK_PAID_INN;
    }
    if(g->room==7) {
        if(absolute(g->x-136)<9&&absolute(g->y-72)<9)return TALK_MONSTERS;
        if(absolute(g->x-152)<9&&absolute(g->y-88)<9)return TALK_LUCK;
        if(absolute(g->x-40)<9&&absolute(g->y-104)<9)return TALK_KING;
    }
    return 0;
#endif
}
/* The ROM's 4x3 foot-neighborhood test and corner guidance (3321..33BA).
 * Tiles use the source map's bit 15 collision flag, not pixel colors. */
static uint8_t movement(Game *g,uint8_t d) {
    uint8_t c[12],i;
    int16_t x=(g->x-12)>>3,y=(g->y-12)>>3;
    for(i=0;i<12;i++) c[i]=game_solid(g->room,x+(i&3),y+i/4);
    if(d==0) {
        if(!c[1]) { if(!c[2]) return 0; if(!c[4]) return 2; }
        else if(!c[2]&&!c[7]) return 3;
    } else if(d==1) {
        if(!c[10]) { if(!c[9]) return 1; if(!c[2]&&!c[7]) return 3; }
        else if(!c[9]&&!c[4]) return 2;
    } else if(d==2) {
        if(!c[4]) return 2;
        if(!c[0]&&!c[1]&&!c[2]) return 0;
        if(!c[8]&&!c[9]&&!c[10]) return 1;
    } else {
        if(!c[7]) return 3;
        if(!c[3]&&!c[2]&&!c[1]) return 0;
        if(!c[11]&&!c[10]&&!c[9]) return 1;
    }
    return 255;
}
static uint8_t random_byte(Game *g) {
    g->random=(uint8_t)(g->random*109+89);return g->random;
}
static void move_enemy(Game *g,Enemy *e) {
    int16_t x=e->x+dx(e->direction),y=e->y+dy(e->direction);
    if(x<12||x>244||y<20||y>152||
       game_enemy_solid(g->room,(x-5)>>3,(y-8)>>3)||
       game_enemy_solid(g->room,(x+4)>>3,(y-8)>>3)) e->decision=0;
    else { e->x=x;e->y=y; }
}
static uint8_t enemy_clear(Game *g,Enemy *e,uint8_t d) {
    int16_t x=e->x,y=e->y;
    if(d==0) {if(y<25)return 0;y-=16;x-=8;}
    if(d==1) {if(y>=152)return 0;x-=8;}
    if(d==2) {if(x<17)return 0;x-=16;y-=8;}
    if(d==3) {if(x>=232)return 0;x+=8;y-=8;}
    return !game_enemy_solid(g->room,x>>3,y>>3)&&
           (d>=2||!game_enemy_solid(g->room,(x>>3)+1,y>>3));
}
static uint8_t near_peer(const Game *g,const Enemy *e){
    return g->net_mode==1&&g->peer_room==g->room&&!(g->peer_pose&128)&&
        (!g->health||absolute(e->x-g->peer_x)+absolute(e->y-g->peer_y)<absolute(e->x-g->x)+absolute(e->y-g->y));
}
static void shoot(Game *g,const Enemy *e) {
    uint8_t i;
    for(i=0;i<4;i++)if(!g->projectiles[i].life) {
        Projectile *p=&g->projectiles[i];
        ++g->shot_generation[i];
        p->kind=e->kind==51||GAME_FLY(e->kind)?4:e->kind==46?3:e->kind==42?2:e->kind==33?1:0;
        p->reflected=0;
        p->x=e->x;p->y=e->y-(p->kind>=3?4:8);p->direction=e->direction;p->life=p->kind>=3?96:128;
          if(p->kind>=3){
              int16_t x=(near_peer(g,e)?g->peer_x:g->x)-p->x,y=(near_peer(g,e)?g->peer_y:g->y)-p->y;
              p->direction=(x<0?4:0)|(y<0?0:2)|(absolute(y)<absolute(x)?1:0);
          }
          return;
    }
}
static void update_statues(Game *g){
    if(!GAME_STATUES(g->room)||g->net_mode==2)return;
    /* The shared environmental clock is independent of monster slots. */
    if(g->statue_freeze){--g->statue_freeze;return;}
    for(uint8_t i=0;i<2;i++){
        if(g->statues[i])--g->statues[i];
        if(!g->statues[i]){
            if((random_byte(g)&15)>=8){Enemy origin;if(game_statue(g->room,i,&origin))shoot(g,&origin);}
            g->statues[i]=113+(random_byte(g)&15);
        }
    }
}
static int16_t leap_offset(uint8_t field,uint8_t down){
    /* Source 420D: 8.8 vertical drift +/-128, lift 1056, gravity -64.
     * Subtract height before rounding, including negative screen Y. */
    return ((int16_t)field*((int16_t)field-(down?28:36)))>>3;
}
static void enemy_update(Game *g,uint8_t i) {
    Enemy *e=&g->enemies[i];uint8_t r;
#ifdef GAW_DUNGEON_COMBAT
    if(e->kind==67){dungeon_guard_update(g,i);return;}
    if(e->kind==71){dungeon_bat_update(g,i);return;}
    if(e->kind==95){dungeon_bizarrian_update(g,i);return;}
#endif
    if(GAME_FLY(e->kind)){
        Fly *f=&g->fly;
        uint8_t acceleration=e->kind==35?4:6;
        int16_t target_x=near_peer(g,e)?g->peer_x:g->x,target_y=near_peer(g,e)?g->peer_y:g->y;
        /* Source 8642 resets the accumulated speed when its signed high
         * byte reaches magnitude two, then applies the new acceleration. */
        f->vx=(target_x<e->x?-(int16_t)acceleration:acceleration)+(absolute(f->vx>>8)<2?f->vx:0);
        f->vy=(target_y<e->y?-(int16_t)acceleration:acceleration)+(absolute(f->vy>>8)<2?f->vy:0);
        if((f->x>>8)<32||(f->x>>8)>=224)f->vx>>=1;
        if((f->y>>8)<32||(f->y>>8)>=120)f->vy>>=1;
        f->x+=f->vx;f->y+=f->vy;if(f->radius<16)++f->radius;
        e->x=(f->x>>8)+(((int16_t)game_wave(f->phase+64)*f->radius)>>7);
        e->y=(f->y>>8)+(((int16_t)game_wave(f->phase)*(f->radius<12?f->radius:12))>>7);
        f->phase+=5;
        r=((f->phase-32)&192)>>6;e->direction=r==0?1:r==1?2:r==2?0:3;
        if(++g->enemy_state[i]>=10)g->enemy_state[i]=0;
        if(e->decision)--e->decision;
        if(e->kind==36&&!e->decision){shoot(g,e);e->decision=128;}
        return;
    }
    if(e->kind==51){
        uint8_t state=g->enemy_state[i]&7,age=g->enemy_state[i]>>3;
        if(++age>=(state==ENEMY_CHARGE?24:13))age=0;
        g->enemy_state[i]=(age<<3)|state;
        if(state==ENEMY_CHARGE){
            if(!e->decision){g->enemy_state[i]=(age<<3)|ENEMY_SINK;e->decision=40-age;return;}
            uint8_t n=33-e->decision;
            if(n==17)shoot(g,e);
            e->x+=(e->direction&2)?2:-2;
            e->y+=leap_offset(n,e->direction&1)-leap_offset(n-1,e->direction&1);
            --e->decision;return;
        }
        if(e->decision&&--e->decision)return;
        if(state==ENEMY_RISE){g->enemy_state[i]=(age<<3)|ENEMY_CHARGE;e->decision=32;}
        else if(state==ENEMY_SINK){g->enemy_state[i]=(age<<3)|ENEMY_HIDDEN;e->decision=(random_byte(g)&15)|121;}
        else if((g->tick&7)==i){
            uint8_t cell=(random_byte(g)&127)+16;
            int16_t x=(cell&15)*16+8,y=(cell&240)+16;
            uint8_t variants=game_jump_site(g->room,cell);
            if(!variants||absolute(x-g->x)<16||absolute(y-g->y)<16||
               (g->peer_room==g->room&&!(g->peer_pose&128)&&
                (absolute(x-g->peer_x)<16||absolute(y-g->peer_y)<16)))return;
            uint8_t d=random_byte(g)&3;
            if(x<72)d|=2;else if(x>=200)d&=1;
            if(!(variants&(1<<d)))return;
            e->x=x;e->y=y;e->direction=d;e->decision=27-age;
            g->enemy_state[i]=(age<<3)|ENEMY_RISE;
        }
        return;
    }
    if(e->kind==46){
        uint8_t state=g->enemy_state[i];
        if(e->decision&&--e->decision)return;
        if(state==ENEMY_RISE){g->enemy_state[i]=ENEMY_WINDUP;e->decision=48;}
        else if(state==ENEMY_WINDUP){shoot(g,e);g->enemy_state[i]=ENEMY_RECOVER;e->decision=48;}
        else if(state==ENEMY_RECOVER){g->enemy_state[i]=ENEMY_SINK;e->decision=32;}
        else if(state==ENEMY_SINK){g->enemy_state[i]=ENEMY_HIDDEN;e->decision=(random_byte(g)&31)|96;}
        else if((g->tick&7)==i){
            uint8_t cell=(random_byte(g)&127)+16;int16_t x=(cell&15)*16+8,y=(cell&240)+16;
            if(game_water_site(g->room,cell)&&absolute(x-g->x)>=16&&absolute(y-g->y)>=16&&
               (g->peer_room!=g->room||(g->peer_pose&128)||(absolute(x-g->peer_x)>=16&&absolute(y-g->peer_y)>=16))){
                e->x=x;e->y=y;g->enemy_state[i]=ENEMY_RISE;e->decision=32;
            }
        }
        return;
    }
    if((g->enemy_state[i]&7)==ENEMY_CHARGE){
        if(!e->decision){e->decision=8;return;} /* Original charge setup field. */
        move_enemy(g,e);
        if(!e->decision){g->enemy_state[i]=ENEMY_CHOOSE;return;}
        if(--e->decision)return;
        if(!(g->enemy_state[i]>>3)||!enemy_clear(g,e,e->direction))g->enemy_state[i]=ENEMY_CHOOSE;
        else {g->enemy_state[i]-=8;e->decision=8;}
        return;
    }
    if(g->enemy_state[i]==ENEMY_WINDUP) {
        if(e->decision&&--e->decision)return;
        if(e->kind!=43)shoot(g,e);
        e->decision=e->kind==42||e->kind==43?16:8;g->enemy_state[i]=ENEMY_RECOVER;return;
    }
    if(g->enemy_state[i]==ENEMY_RECOVER) {
        if(e->decision&&--e->decision)return;
        g->enemy_state[i]=ENEMY_CHOOSE;return;
    }
    if(g->enemy_state[i]==ENEMY_CHOOSE) {
        uint8_t d=random_byte(g)>>6;
        if(!enemy_clear(g,e,d))return;
        e->direction=d;e->decision=e->kind==42||e->kind==44?8:e->kind<=33||e->kind==41||e->kind==43||e->kind==58?16:32;
        g->enemy_state[i]=ENEMY_WALK;return;
    }
    if(e->decision) {
        /* Source tables: type 32 = 128/256px, type 38 = 64/256px.
         * Negative fixed-point motion rounds downward on its first tick. */
        uint8_t mask=e->kind==42||e->kind==44?0:e->kind<=33||e->kind==41||e->kind==43||e->kind==58?1:3;
        uint8_t step=!mask||((e->direction==0||e->direction==2)?!(e->decision&mask):((e->decision&mask)==1));
        if(step)move_enemy(g,e);
        if(e->decision)--e->decision;
        if(e->decision)return;
    }
    if(!enemy_clear(g,e,e->direction)) {g->enemy_state[i]=ENEMY_CHOOSE;return;}
    if(e->kind==44){
        /* Source 897A: horizontal motion continues unconditionally.
         * Vertical motion may turn (4/16), continue (10/16), or rest (2/16). */
        if(e->direction<2){
            r=random_byte(g)&15;
            if(r<4){g->enemy_state[i]=ENEMY_CHOOSE;return;}
            if(r>=14){g->enemy_state[i]=ENEMY_RECOVER;e->decision=64;return;}
        }
        e->decision=8;return;
    }
    r=random_byte(g)>>4;
    if(e->kind==38||e->kind==39) {
        if(!r)g->enemy_state[i]=ENEMY_CHOOSE;
        else e->decision=32;
        return;
    }
    if(e->kind==43){
        if(r<4){g->enemy_state[i]=ENEMY_CHOOSE;return;}
        if(r>=14&&(e->x&8)&&!(e->y&8)){
            uint8_t slot=game_burn_slot(g->room,e->x,e->y);
            if(slot!=255&&!(g->burned[slot>>3]&(1<<(slot&7)))){
                g->burned[slot>>3]|=1<<(slot&7);g->room_changed=1;
                e->decision=32;g->enemy_state[i]=ENEMY_WINDUP;return;
            }
        }
        e->decision=16;return;
    }
    if(r<(e->kind==58?4:2)) {g->enemy_state[i]=ENEMY_CHOOSE;return;}
    if(r>=(e->kind==58?10:8)) {
        int16_t target_x=g->x,target_y=g->y;
        if(near_peer(g,e)) {
            target_x=g->peer_x;target_y=g->peer_y;
        }
        if((target_x&~15)==(e->x&~15))e->direction=target_y<e->y?0:1;
        else if((target_y&~15)==(e->y&~15))e->direction=target_x<e->x?2:3;
        else {e->decision=e->kind==42?8:16;return;}
        if(e->kind==41){e->decision=16;return;}
        if(e->kind==58){g->enemy_state[i]=ENEMY_CHARGE|(31<<3);e->decision=0;return;}
        e->decision=16;g->enemy_state[i]=ENEMY_WINDUP;return;
    }
    e->decision=e->kind==42?8:16;
}
static void hurt_player(Game *g,uint8_t damage,int16_t source_x,int16_t source_y,uint8_t source_direction) {
    uint8_t d,blocked;
    int16_t tx=(g->x-12)>>3,ty=(g->y-12)>>3;
    if(g->invincible||!g->health)return;
    /* Source 37DA..386D: choose the attacker's axis, snap to the nearest
     * eight-pixel grid, then displace one tile unless terrain blocks it. */
    d=source_direction<2?(g->y<source_y?0:1):(g->x<source_x?2:3);
    blocked=d==0?(game_solid(g->room,tx+1,ty)||game_solid(g->room,tx+2,ty)):
            d==1?(game_solid(g->room,tx+1,ty+2)||game_solid(g->room,tx+2,ty+2)):
            game_solid(g->room,tx+(d==2?0:3),ty+1);
    if((d==0&&g->y>=17)||(d==1&&g->y<160)||(d==2&&g->x>=17)||(d==3&&g->x<240)) {
        g->x=(g->x+4)&~7;g->y=(g->y+4)&~7;
        if(!blocked) {g->x+=dx(d)*8;g->y+=dy(d)*8;}
    }
    g->steps=g->walk=g->attack=g->attack_queued=0;
    g->health=g->health>damage?g->health-damage:0;
    g->invincible=48;g->sounds|=SFX_HURT;
    if(!g->health){
        g->death_timer=GAME_PLAYER_DEATH_FRAMES;g->invincible=g->walk=0;
        g->paused=g->map_open=g->dialog=0;g->sounds=SFX_DEATH;
    }
}
static int8_t aimed_step(uint8_t life,uint8_t large,uint8_t negative,uint8_t kind){
    uint16_t v=kind==4?(large?295:122):(large?354:146),at=(uint16_t)(96-life)*v;
    return negative?-(int8_t)(((at+v+255)>>8)-((at+255)>>8)):(int8_t)(((at+v)>>8)-(at>>8));
}
static void update_projectiles(Game *g) {
    uint8_t i;
    for(i=0;i<4;i++) {
        Projectile *p=&g->projectiles[i];uint8_t n;int8_t mx,my;
        uint8_t heading=p->kind>=3?((p->direction&1)?((p->direction&4)?2:3):((p->direction&2)?1:0)):p->direction;
        if(!p->life)continue;
        if(g->net_mode==2)n=0;
        else if(p->kind>=3)n=0;
        else if(p->kind)n=(p->direction<2?p->direction==0:p->direction==2)?((p->life&3)==1?1:2):((p->life&3)==0?1:2);
        else {
            n=(p->life&1)?2:1;
            if(p->direction==0||p->direction==2)n=3-n;
        }
        mx=dx(p->direction)*n;my=dy(p->direction)*n;
        if(g->net_mode!=2&&p->kind>=3){
            mx=aimed_step(p->life,p->direction&1,p->direction&4,p->kind);
            my=aimed_step(p->life,!(p->direction&1),!(p->direction&2),p->kind);
            n=absolute(mx)>absolute(my)?absolute(mx):absolute(my);
        }
        /* Test each pixel so a two-pixel step cannot cross a thin obstacle. */
        while((n--||g->net_mode==2)&&p->life) {
            if(g->net_mode!=2){
                if(mx){int8_t step=mx>0?1:-1;p->x+=step;mx-=step;}
                if(my){int8_t step=my>0?1:-1;p->y+=step;my-=step;}
            }
            if(p->x<4||p->x>251||p->y<8||p->y>159||(p->kind<3&&game_shot_solid(g->room,p->x>>3,(p->y-8)>>3)))p->life=0;
            else if(!p->reflected&&shot_contact(p->x-g->x,p->y-g->y)) {
                /* Starting shield capacity is eight damage (bank 12:A269).
                 * Source 2E08..2E9D disables shielding during weapon attacks. */
                if((!p->kind||p->kind==4)&&!g->attack&&!g->invincible&&g->health&&g->direction==(heading^1)) {
                    if(g->net_mode==2){if(game_net_event(g,NET_SHOT,i,2))g->sounds|=SFX_BLOCK;break;}
                    p->direction^=p->kind==4?6:1;p->reflected=1;p->life=10;
                    g->sounds|=SFX_BLOCK;break;
                }
                if(g->net_mode!=2||game_net_event(g,NET_SHOT,i,0)){
                    hurt_player(g,p->kind==4?8:p->kind>=2?12:p->kind?10:4,p->x,p->y,heading);if(g->net_mode!=2)p->life=0;
                }
            }
            if(g->net_mode==2)break;
        }
        if(p->life&&g->net_mode!=2)--p->life;
    }
}
void game_damage_enemy(Game *g,uint8_t i,uint8_t direction) {
    Enemy *e;if(i>=GAME_ENEMIES||direction>3)return;e=g->enemies+i;if(!e->hp)return;
                /* A trusted guest may already have observed appearance end. */
                if(g->enemy_state[i]==ENEMY_APPEAR){g->enemy_state[i]=ENEMY_CHOOSE;e->decision=0;}
                e->stun=20;if(e->kind!=51&&!GAME_FLY(e->kind))e->direction=direction;
                if(e->kind!=46&&e->kind!=51&&!GAME_FLY(e->kind)){g->enemy_state[i]=ENEMY_CHOOSE;e->decision=0;}
                if(e->hp>2&&(g->can_split&(1<<i))) {
                    uint8_t j;g->can_split&=~(1<<i);
                    for(j=0;j<GAME_ENEMIES;j++)if(!g->enemies[j].hp&&!g->enemies[j].drop&&g->enemy_state[j]!=ENEMY_DYING) {
                        ++g->generation[j];g->enemies[j]=*e;g->enemies[j].direction^=1;
                        g->can_split&=~(1<<j);
                        g->enemy_state[j]=ENEMY_CHOOSE;g->hit_mask|=1<<j;break;
                    }
                }
                if(e->hp<=2) {
                    e->hp=0;e->drop=game_loot(e->kind,random_byte(g));
                    /* Original type-1 burst precedes the pickup. Keep the
                     * selected reward hidden until all four poses finish. */
                    e->stun=0;e->decision=GAME_DEATH_FRAMES;g->enemy_state[i]=ENEMY_DYING;
                    g->can_split&=~(1<<i);game_set_defeated(g,g->room,game_defeated(g,g->room)|(1<<i));g->sounds|=SFX_KILL;
                }
                else e->hp-=2;
}
void game_award(Game *g,uint8_t loot) {
    uint8_t n;
    if(loot==LOOT_HORN||loot==LOOT_HORNS){
        uint16_t coins=g->coins+(loot==LOOT_HORNS?5:1);g->coins=coins>255?255:coins;
    } else if((loot==LOOT_HEALTH||loot==LOOT_FULL_HEALTH)&&g->health){
        n=g->health+(loot==LOOT_HEALTH?8:24);g->health=n>24?24:n;
    } else if(loot==LOOT_MAGIC){n=g->mana+8;g->mana=n>24?24:n;}
    else if(loot==LOOT_FREEZE&&g->net_mode!=2){
        /* The source clock freezes monsters for 255 fields, but not shots.
         * Alive actors borrow their otherwise-unused drop byte as a timer. */
        for(n=0;n<GAME_ENEMIES;n++)if(g->enemies[n].hp)g->enemies[n].drop=255;
        if(GAME_STATUES(g->room))g->statue_freeze=255;
    }
    if(loot==LOOT_KEY&&g->keys<99)++g->keys;
    if(loot>=LOOT_HORN&&loot<=LOOT_KEY)g->sounds|=SFX_PICKUP;
}
uint8_t game_collect(Game *g,uint8_t i) {
    if(i>=GAME_ENEMIES||!g->health)return 0;
    Enemy *e=g->enemies+i;uint8_t reward=e->drop;if(e->hp||!reward||g->enemy_state[i]==ENEMY_DYING)return 0;
#ifdef GAW_DUNGEON_COMBAT
    if(i==6&&reward==LOOT_KEY&&!e->kind&&dungeon_key_receipt(g->room)){e->drop=0;dungeon_merge_quests(g,dungeon_key_receipt(g->room));return 0;}
#endif
    e->drop=0;game_award(g,reward);return reward;
}
void game_update(Game *g,uint8_t buttons) {
#ifdef GAW_DUNGEON_COMBAT
    dungeon_geometry_sync(g);
#endif
    uint8_t pressed=buttons&~g->previous,i;
    g->previous=buttons;g->sounds=0;
    if(g->title){title_update(g,pressed);return;}
    if(g->net_mode){++g->tick;if(g->invincible)--g->invincible;}
    if(!g->health) {
        if(g->death_timer){--g->death_timer;if(!g->net_mode)++g->tick;goto battle;}
        if(pressed&PAUSE) { game_retry(g);g->previous=buttons; } if(g->net_mode)goto battle;return; }
    if(g->dialog) {
        if(pressed&(PAUSE|ITEMS))g->dialog=0;
        else if(g->dialog==TALK_SHOP||g->dialog==TALK_ITEMS) {
            uint8_t last=g->dialog==TALK_ITEMS?3:2;
            if(pressed&UP)g->menu=g->menu?g->menu-1:last;
            if(pressed&DOWN)g->menu=g->menu==last?0:g->menu+1;
            if(pressed&ATTACK) {
                if(g->dialog==TALK_SHOP) {
                    uint8_t item=game_shop_item(g->room,g->menu),price=game_shop_price(g->room,item);
                    if((item==0&&g->keys==255)||(item==1&&g->feather)||(item==2&&g->oil)||(item==3&&g->apple))g->dialog=TALK_FULL;
                    else if(g->coins<price)g->dialog=TALK_POOR;
                    else {
                        g->coins-=price;
                        if(item==0)++g->keys;
                        else if(item==1)g->feather=1;
                        else if(item==2)g->oil=1;
                        else g->apple=1;
                        g->dialog=TALK_BOUGHT;
                    }
                } else if(!g->menu)g->dialog=g->keys?TALK_KEYS:TALK_EMPTY;
                else if(g->menu==1)g->dialog=!g->feather?TALK_EMPTY:GAME_INTERIOR(g->room)?TALK_OUTDOORS:TALK_FEATHER;
                else if(g->menu==2)g->dialog=g->oil?TALK_OIL:TALK_EMPTY;
                else g->dialog=!g->apple?TALK_EMPTY:g->health==24?TALK_FULL_LIFE:TALK_APPLE;
            }
        }
        else if(pressed&ATTACK) {
            if(g->dialog==TALK_INN||g->dialog==TALK_PAID_INN) {
                if(g->dialog==TALK_PAID_INN){
                    if(g->coins<20){g->dialog=TALK_INN_POOR;if(g->net_mode)goto battle;return;}
                    g->coins-=20;
                }
                g->health=24;g->dialog=TALK_RESTED;
                /* Native section rule: replenish encounters so this small
                 * resident world can support the shop's repeatable economy. */
                memset(g->defeated,0,sizeof(g->defeated));
            }
            else if(g->dialog==TALK_APPLE){
                if(g->apple&&g->health<24){g->apple=0;g->health=24;}
                g->dialog=0;
            }
            else if(g->dialog==TALK_SAVE)g->save_requested=1;
            else if(g->dialog==TALK_NEW_GAME) {game_reset(g);g->previous=buttons;}
            else if(g->dialog==TALK_TITLE){g->start_requested=START_TITLE;g->dialog=0;return;}
            else if(g->dialog==TALK_FEATHER) {
                if(g->feather) {
                    g->feather=0;g->dialog=0;
                    if(g->checkpoint)game_checkpoint(g);
                    else {g->room=3;g->x=136;g->y=112;g->direction=1;enter(g);}
                }
            }
            else if(g->dialog==TALK_POOR||g->dialog==TALK_FULL||g->dialog==TALK_BOUGHT)g->dialog=TALK_SHOP;
            else if(g->dialog==TALK_EMPTY||g->dialog==TALK_OIL||g->dialog==TALK_KEYS||g->dialog==TALK_OUTDOORS||g->dialog==TALK_FULL_LIFE)g->dialog=TALK_ITEMS;
            else g->dialog=0;
        }
        if(g->net_mode)goto battle;
        return;
    }
    if(pressed&PAUSE) {if(g->map_open)g->map_open=0;else g->paused^=1;}
    if(pressed&MAP) {
        if(g->paused) {g->dialog=TALK_TITLE;return;}
        g->map_open^=1;
    }
    if(g->paused||g->map_open){if(g->net_mode)goto battle;return;}
    if(pressed&ITEMS) {g->menu=0;g->dialog=TALK_ITEMS;if(g->net_mode)goto battle;return;}
    if((pressed&ATTACK)&&!g->steps&&!g->attack&&(g->dialog=conversation(g))) {g->menu=0;return;}
    if(pressed&ATTACK)g->attack_queued=8;
    else if(g->attack_queued)--g->attack_queued;
    if(!g->net_mode){++g->tick;if(g->invincible)--g->invincible;}
    if(g->attack) --g->attack;
    if(!g->attack&&!g->steps&&((buttons&ATTACK)||g->attack_queued)) {
        g->attack_queued=0;
        g->attack=24;g->hit_mask=0;++g->attack_id;g->sounds|=SFX_AXE;
    }
    /* The original house portal triggers on intent before blocked-foot motion. */
    if(!g->attack&&!g->steps&&g->room==35&&g->x==104&&g->y==80&&(buttons&UP)){
        g->room=GAME_NORTH_HOUSE;g->x=136;g->y=152;g->direction=0;enter(g);return;
    }
    if(!g->attack&&!g->steps&&(buttons&15)) {
        uint8_t wanted=g->direction,actual;
        if(!(buttons&(1<<wanted))) for(wanted=0;wanted<4;wanted++) if(buttons&(1<<wanted)) break;
        g->direction=wanted;
        actual=movement(g,wanted);
        if(actual<4) { g->move_direction=actual;g->steps=5;g->walk=(g->walk+1)&3; }
    }
    if(g->steps) {
        uint8_t d=g->move_direction,n;
        /* 8.8 velocities +410 / -409, snapping to the 8px grid after 5 ticks. */
        n=(d==0||d==2)?(g->steps==3||g->steps==1?1:2):(g->steps==5||g->steps==3?1:2);
        g->x+=dx(d)*n;g->y+=dy(d)*n;--g->steps;
        if(GAME_INTERIOR(6)&&g->room==2&&d==0&&
           ((g->x==136&&g->y<=64&&g->y>=56)||(g->x==72&&g->y<=96&&g->y>=88))) {
            g->room=g->x==136?6:7;g->x=136;g->y=152;g->direction=0;enter(g);return;
        }
        if(GAME_INTERIOR(g->room)&&g->y>=160) {
            uint8_t house=g->room;
            g->room=GAME_INTERIOR_PARENT(house);g->x=house==GAME_NORTH_HOUSE?104:house==6?136:72;g->y=house==6||house==GAME_NORTH_HOUSE?80:112;g->direction=1;
            enter(g);return;
        }
        {
            uint8_t exit_dir=255,next;
            if(g->x<=0)exit_dir=2;
            if(g->x>=256)exit_dir=3;
            if(g->y<=8)exit_dir=0;
            if(g->y>=160)exit_dir=1;
            if(exit_dir<4&&(next=game_neighbor(g->room,exit_dir))!=255) {
                g->room=next;
                if(exit_dir==0)g->y=152;
                if(exit_dir==1)g->y=16;
                if(exit_dir==2)g->x=240;
                if(exit_dir==3)g->x=16;
                enter(g);return;
            }
        }
    }
battle:
    if(g->net_mode&&(g->paused||g->map_open||g->dialog||!g->health))g->attack=g->attack_queued=0;
    update_projectiles(g);
    update_statues(g);
    for(i=0;i<GAME_ENEMIES;i++) {
        Enemy *e=&g->enemies[i];int16_t x,y;uint8_t frozen=e->drop;
        if(!e->hp&&g->enemy_state[i]==ENEMY_DYING){
            if(g->net_mode!=2&&!--e->decision){
                g->enemy_state[i]=e->kind==51?ENEMY_HIDDEN:ENEMY_CHOOSE;
                /* A fresh 360-field pickup lifetime starts after the burst. */
                e->stun=1;e->decision=104;
            }
            continue;
        }
        if(!e->hp&&e->drop) {
            if(g->net_mode!=2&&(e->stun||e->decision)){
                if(!e->decision)--e->stun;
                --e->decision;
                if(!e->stun&&!e->decision){e->drop=0;continue;}
            }
            if(g->health&&(pickup_contact(e->drop,e->x-g->x,e->y-g->y)||
               axe_contact(e->drop,g->direction,g->attack,e->x-g->x,e->y-g->y))) {
                if(g->net_mode==2)game_net_event(g,NET_PICKUP,i,0);
                else game_collect(g,i);
            }
            continue;
        }
        if(!e->hp) continue;
        if(g->enemy_state[i]==ENEMY_APPEAR){
            if(g->net_mode!=2){
                if(e->drop)--e->drop;
                else if(!--e->decision)g->enemy_state[i]=ENEMY_CHOOSE;
            }
            continue;
        }
        x=e->x-g->x;y=e->y-g->y;
        if((e->kind!=46||g->enemy_state[i]==ENEMY_WINDUP||g->enemy_state[i]==ENEMY_RECOVER)&&
           (e->kind!=44||g->enemy_state[i]==ENEMY_RECOVER)&&
           (e->kind!=51||(g->enemy_state[i]&7)==ENEMY_CHARGE)&&!(g->hit_mask&(1<<i))) {
            if(axe_contact(e->kind,g->direction,g->attack,x,y)) {
                if(g->net_mode!=2||game_net_event(g,NET_HIT,i,g->direction|((g->attack_id&63)<<2))) {
                    g->hit_mask|=1<<i;
                    if(g->net_mode!=2)game_damage_enemy(g,i,g->direction);
                    else e->stun=20;
                }
            }
        }
        if(!e->hp) continue;
        /* Leaf startup accepts axe hits but starts body attacks only when ready. */
        if(g->enemy_state[i]==ENEMY_LEAF_START){
            if(g->net_mode!=2){
                if(e->drop)--e->drop;
                else if(!--e->decision)g->enemy_state[i]=ENEMY_CHOOSE;
            }
            continue;
        }
        if(e->drop){if(g->net_mode!=2)--e->drop;if(e->stun)--e->stun;}
        else if(e->stun) {if(g->net_mode!=2){--e->stun;if(e->stun>14&&e->kind!=46&&e->kind!=51&&!GAME_FLY(e->kind))move_enemy(g,e);}continue;}
        else if(g->net_mode!=2)enemy_update(g,i);
        if(e->kind==46&&g->enemy_state[i]!=ENEMY_WINDUP&&g->enemy_state[i]!=ENEMY_RECOVER)continue;
        if(e->kind==51&&(g->enemy_state[i]&7)!=ENEMY_CHARGE)continue;
        if(GAME_FLY(e->kind)&&frozen)continue;
        if(!g->invincible&&body_contact(e->kind,e->x-g->x,e->y-g->y)) {
            hurt_player(g,e->kind==46||e->kind==51?12:e->kind==42?10:e->kind==41
#ifdef GAW_DUNGEON_COMBAT
                ||e->kind==95
#endif
                ?8:e->kind==33||e->kind==36||e->kind==58?6:e->kind==38||e->kind==35
#ifdef GAW_DUNGEON_COMBAT
                ||e->kind==71
#endif
                ?2:4,e->x,e->y,e->kind==51?((e->direction&2)?3:2):e->direction);
        }
    }
#ifdef GAW_DUNGEON_COMBAT
    dungeon_room_update(g);
#endif
}
