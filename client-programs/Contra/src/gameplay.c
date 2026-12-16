/* First native Jungle slice, translated from the supplied US disassembly.
 * References: bank7 player state/jump/ledge/collision routines, bank6 normal
 * rifle velocities, bank2 scroll enemy triggers, bank0 soldier walk/ledge
 * and sniper routines $8958-$8b48, bank7 quadrant aim and bullet velocities.
 * Enemy scheduling and water exit are bounded first-pass implementations;
 * this module does not claim full original-engine or TAS state parity.
 */
#include "gameplay.h"
#include <string.h>
#ifdef JUNGLE_HOST
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#else
#include <avr/pgmspace.h>
#endif
#include "gameplay_data.h"
JungleGame jungle_game;
uint8_t JungleEnemyIsBackground(const JungleEnemy *e){
    uint8_t kind=e->attributes&ENEMY_KIND_MASK;
    return (kind&32)||kind==ENEMY_RED_TURRET;
}

enum {RIGHT=1,LEFT=2,DOWN=4,UP=8,START=16,SELECT=32,FIRE=64,JUMP=128};
static const uint8_t aim_table[32] PROGMEM={
    2,2,7,2,4,3,6,2,0,1,8,2,7,2,7,2,
    7,2,7,2,5,3,6,2,9,1,8,2,7,2,7,2};
static const int8_t bullet_origin[2][24] PROGMEM={
    {5,-27,13,-16,16,-5,13,6,16,9,-16,9,-13,6,-16,-5,-13,-16,-5,-27,0,0,0,16},
    {0,-16,15,-15,16,0,15,15,0,16,0,16,-15,15,-16,0,-15,-15,0,-16,0,16,0,16}};
static const int16_t bullet_dx[12] PROGMEM={0,543,768,543,768,-768,-543,-768,-543,0,0,0};
static const int16_t bullet_dy[12] PROGMEM={-768,-543,0,543,0,0,543,0,-543,-768,-768,768};

uint8_t JungleCollision(uint16_t x,int16_t y){
    if(jungle_game.boss_phase && x>=3200 && x<3328 && y>=144 && y<208){
        uint8_t cell=((x-3200)>>5)*2+(y>=176);
        if(cell<jungle_game.boss_phase)return 0;
    }
    if(y>=112 && y<144)for(uint8_t bridge=0;bridge<2;bridge++){
        uint16_t left=bridge?1056:768;
        uint8_t age=jungle_game.bridge_age[bridge];
        if(age>=32 && x>=left && x<left+128 && ((x-left)>>5)<1+(age-32)/32)return 0;
    }
    y-=16; /* Jungle VERTICAL_SCROLL=$e0; graphics omit the top 16 NES lines. */
    if(x>=JUNGLE_NES_WIDTH || y<0 || y>=224)return 0;
    uint8_t cell=x>>4;
    uint8_t packed=pgm_read_byte(jungle_collision+((uint8_t)y>>4)*JUNGLE_COLLISION_STRIDE+(cell>>2));
    return (packed>>(6-((cell&3)<<1)))&3;
}
/* 6502 ADC low-byte carry, including negative fractional velocities. */
static int16_t integrate(int16_t value,uint8_t *fraction,int16_t velocity){
    uint16_t sum=(uint16_t)*fraction+(uint8_t)velocity;
    *fraction=sum;
    return value+(velocity>>8)+(sum>>8);
}
static void spawn_player(JunglePlayer *p){
    memset(p,0,sizeof(*p));
    p->x=jungle_game.camera+(p==&jungle_game.player?48:80);p->y=32;p->edge=0x81;
    p->fall_freeze=32;p->invincible=128;p->aim=2;
}
void JungleGameStart(uint8_t players){
    memset(&jungle_game,0,sizeof(jungle_game));
    jungle_game.lives=3;jungle_game.generation=96;
    jungle_game.players=players==2?2:1;jungle_game.lives2=3;
    jungle_game.rng=0xace1;
    spawn_player(&jungle_game.player);
    if(jungle_game.players==2)spawn_player(&jungle_game.player2);
    else jungle_game.player2.state=2;
}
void JungleGameInit(void){JungleGameStart(1);}
static void kill_player(JunglePlayer *p){
    if(p->state)return;
    p->state=1;p->timer=60;p->vy=-640;p->jump=p->edge=p->water=0;
    jungle_game.deaths++;
    jungle_game.events|=4;
}
static uint8_t can_drop(JunglePlayer *p){
    int16_t y=(p->y+32)&~15;
    while(y<224){if(JungleCollision(p->x,y))return 1;y+=16;}
    return 0;
}
static void land(JunglePlayer *p,uint8_t code){
    p->y=(p->y&~15)+4;p->vy=0;p->jump=p->edge=0;
    p->water=code==2;p->animation=0;
    /* The original jump coefficient is deliberately retained on landing. */
}
static void fire_bullet(JunglePlayer *p){
    uint8_t direction=p->aim;
    if(p->jump && (direction==4||direction==5))direction=11;
    if(p->water && direction>=3 && direction<=6)return;
    uint8_t first=p==&jungle_game.player?0:GAME_PLAYER_SLOTS;
    static const int8_t fan[5] PROGMEM={0,-1,1,-2,2};
    uint8_t emitted=0,wanted=p->weapon==3?5:1;
    uint8_t cap=p->weapon==3?GAME_PLAYER_SLOTS:GAME_PLAYER_BULLETS;
    for(uint8_t i=first;i<first+cap;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        memset(b,0,sizeof(*b));b->active=1;
        b->x=p->x+(int8_t)pgm_read_byte(&bullet_origin[!!p->jump][direction*2]);
        b->y=p->y+(int8_t)pgm_read_byte(&bullet_origin[!!p->jump][direction*2+1]);
        b->vx=pgm_read_word(bullet_dx+direction);
        b->vy=pgm_read_word(bullet_dy+direction);
        if(p->weapon==3){
            int8_t spread=(int8_t)pgm_read_byte(fan+emitted);
            int16_t vx=b->vx,vy=b->vy;b->vx=vx-vy*spread/4;b->vy=vy+vx*spread/4;
        }
        if(p->rapid){b->vx+=b->vx/2;b->vy+=b->vy/2;}
        if(p->weapon==4){b->active=5;b->vx*=2;b->vy*=2;}
        if(p->weapon==2)b->active=6;
        jungle_game.shots++;jungle_game.events|=1;
        if(++emitted==wanted)return;
    }
}
static void update_player(JunglePlayer *p,uint8_t pad,uint8_t pressed){
    JungleGame *g=&jungle_game;
    if(p->state){
        if(p->state==2)return;
        p->vy+=35;p->y=integrate(p->y,&p->fraction,p->vy);
        if(!--p->timer){
            uint8_t *lives=p==&g->player?&g->lives:&g->lives2;
            if(*lives){(*lives)--;spawn_player(p);}
            else p->state=2;
        }
        return;
    }
    if(p->barrier){p->barrier--;p->invincible=2;}
    if(p->invincible)p->invincible--;
    if(p->reload)p->reload--;
    uint8_t direction=pad&15;
    p->aim=pgm_read_byte(aim_table+(p->facing?16:0)+direction);
    if(p->aim<4)p->facing=0;else if(p->aim>5)p->facing=1;
    uint8_t support=JungleCollision(p->x,p->y+16);
    if(!p->jump&&!p->edge){
        if(!support){p->edge=p->facing?0x41:0x21;p->fall_freeze=p->y+20;}
        else p->water=support==2;
    }
    if(!p->reload && ((pressed&FIRE) || ((pad&FIRE)&&p->weapon))){
        fire_bullet(p);p->reload=p->weapon?(p->rapid?4:8):0;
    }
    int8_t dx=0;
    if(p->edge){
        if(p->y>=p->fall_freeze && support)land(p,support);
        else{
            p->vy+=35;p->y=integrate(p->y,&p->fraction,p->vy);
            if(p->y>=p->fall_freeze && (pad&(LEFT|RIGHT)))
                p->edge=(p->edge&0x9f)|((pad&LEFT)?0x40:0x20);
            dx=(p->edge&0x40)?-1:((p->edge&0x20)?1:0);
        }
    }else if(p->jump){
        uint8_t landed=0,jump_code=p->jump;
        if(p->vy>=0){
            uint8_t fast=p->vy>>8;
            if(fast>=4 || (fast>=1 && (p->y&15)<8)){
                if(support){land(p,support);landed=1;}
            }
        }else if(JungleCollision(p->x,p->y-10)==3)p->vy=0;
        if(!landed){p->vy+=35;p->y=integrate(p->y,&p->fraction,p->vy);}
        if(pad&(LEFT|RIGHT))jump_code=(jump_code&0x9f)|((pad&LEFT)?0x40:0x20);
        dx=(jump_code&0x40)?-1:((jump_code&0x20)?1:0);
        if(!landed)p->jump=jump_code;
    }else if(pressed&JUMP){
        if(direction==DOWN){
            if(can_drop(p)){p->edge=0x81;p->fall_freeze=p->y+20;}
        }else{
            p->jump=p->facing?0x91:0x11;
            p->vy=(int16_t)0xfbf0;p->water=0;p->animation=0;
        }
    }else{
        dx=(pad&RIGHT)?1:((pad&LEFT)?-1:0);
        if(p->water&&(pad&DOWN))dx=0;
    }
    if(dx){
        int16_t test_x=p->x+(dx>0?8:-8);
        if(JungleCollision(test_x,p->y)!=3 && JungleCollision(test_x,p->y-10)!=3){
            uint16_t next=p->x+dx;
            if(next>=g->camera+26 && next<=JUNGLE_NES_WIDTH-26)p->x=next;
        }
    }
    p->moving=dx!=0;
    if(p->moving||p->jump){if(++p->animation==240)p->animation=0;}
    if(g->players==2 && p->x>g->camera+230)p->x=g->camera+230;
    if(p->y>=232)kill_player(p);
}
static void update_camera(void){
    JungleGame *g=&jungle_game;
    uint16_t lead=g->player.x,trail=lead;
    if(g->players==2){
        if(g->player.state==2)lead=trail=g->player2.x;
        else if(g->player2.state!=2){
            if(g->player2.x>lead)lead=g->player2.x;
            if(g->player2.x<trail)trail=g->player2.x;
        }
    }
    uint16_t next=lead>128?lead-128:0;
    if(g->players==2 && g->player.state!=2 && g->player2.state!=2 && next+26>trail)
        next=trail>26?trail-26:0;
    if(next>JUNGLE_CAMERA_MAX)next=JUNGLE_CAMERA_MAX;
    if(next>g->camera)g->camera=next;
    g->reached_end=lead>=JUNGLE_NES_WIDTH-26;
}
static JunglePlayer *enemy_target(const JungleEnemy *e){
    JungleGame *g=&jungle_game;JunglePlayer *a=&g->player,*b=&g->player2;
    if(g->players!=2 || b->state)return a;
    if(a->state)return b;
    int16_t ax=(int16_t)a->x-e->x,ay=a->y-e->y,bx=(int16_t)b->x-e->x,by=b->y-e->y;
    uint16_t da=(ax<0?-ax:ax)+(ay<0?-ay:ay),db=(bx<0?-bx:bx)+(by<0?-by:by);
    return db<da?b:a;
}
static void spawn_soldier(uint16_t x,uint8_t y,uint8_t attributes){
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];if(e->state)continue;
        memset(e,0,sizeof(*e));e->state=1;e->x=x;e->y=y;
        e->vx=-256;e->attributes=attributes;return;
    }
}
static void spawn_sniper(uint16_t x,uint8_t y,uint8_t attributes){
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];if(e->state)continue;
        memset(e,0,sizeof(*e));e->state=1;e->x=x;e->y=y;
        e->vx=-256;e->attributes=ENEMY_SNIPER|attributes;return;
    }
}
static void spawn_gun(uint16_t x,uint8_t y,uint8_t attributes){
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];if(e->state)continue;
        memset(e,0,sizeof(*e));e->state=1;e->x=x;e->y=y;
        e->attributes=ENEMY_ROTATING_GUN|attributes;e->vy=8;e->frame=3;return;
    }
}
static void spawn_turret(uint16_t x,uint8_t y,uint8_t attributes){
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&jungle_game.enemies[i];if(e->state)continue;
        memset(e,0,sizeof(*e));e->state=1;e->x=x;e->y=y;e->vy=8;
        e->attributes=ENEMY_RED_TURRET|attributes;e->frame=22+(attributes&1);return;
    }
}
/* Snipers share the seven actor slots with soldiers. Their otherwise unused
 * movement bytes hold the routine (turns), burst counter (xf), and recoil
 * timer (yf); state still means alive/dying for every actor. */
static uint8_t sniper_angle(const JungleEnemy *e,uint8_t type){
    JunglePlayer *p=enemy_target(e);
    if(type==1)return p->x<e->x?12:0;
    int16_t dx=(int16_t)p->x-e->x,dy=p->y-(e->y-(type==2?16:0));
    uint8_t x=dx<0?-dx:dx,y=dy<0?-dy:dy;
    uint8_t angles=pgm_read_byte(sniper_quadrant_aim+(y>>5)*4+(x>>6));
    uint8_t angle=(x&32)?angles&15:angles>>4;
    if(dx<0)angle=12-angle;
    if(dy<0)angle=24-angle;
    return angle==24?0:angle;
}
static int16_t enemy_component(uint8_t value,uint8_t speed){
    /* bank7 speed 3 adds a quarter; speed 5 adds a half and an eighth,
     * each truncated separately by the original 6502 shifts. */
    return value+(speed==5?(value>>1)+(value>>3):(speed==4?(value>>1):(value>>2)));
}
static uint8_t enemy_fire(uint16_t x,int16_t y,uint8_t angle,uint8_t speed){
    static const uint8_t components[14] PROGMEM={
        0,255,66,247,128,221,181,181,221,128,247,66,255,0};
    if(jungle_game.player.state && (jungle_game.players!=2 || jungle_game.player2.state))return 0;
    for(uint8_t i=GAME_FRIENDLY_BULLETS;i<GAME_BULLETS;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        memset(b,0,sizeof(*b));b->active=2;b->x=x;b->y=y;
        uint8_t direction=angle%12;
        if(direction>6)direction=12-direction;
        b->vx=enemy_component(pgm_read_byte(components+direction*2+1),speed);
        b->vy=enemy_component(pgm_read_byte(components+direction*2),speed);
        if(angle>=7&&angle<18)b->vx=-b->vx;
        if(angle>=13)b->vy=-b->vy;
        return 1;
    }
    return 0;
}
static void sniper_fire(JungleEnemy *e,uint8_t type){
    uint8_t angle=sniper_angle(e,type),folded=(angle+6)%24;
    if(folded>=12)folded=24-folded;
    uint8_t muzzle=folded<5?0:(folded<8?1:2);
    if(type!=1)e->frame=pgm_read_byte(sniper_aim_frames+muzzle);
    e->vx=enemy_target(e)->x<e->x?-256:256;
    int8_t offset=(int8_t)pgm_read_byte(sniper_muzzle_x+muzzle);
    if(enemy_fire(e->x+(e->vx<0?offset:-offset),e->y+(int8_t)pgm_read_byte(sniper_muzzle_y+muzzle),
        angle,pgm_read_byte(sniper_speed+type)))e->yf=6;
}
static void update_sniper(JungleEnemy *e){
    uint8_t type=e->attributes&3;
    if(e->yf)e->yf--;
    if(!e->turns){
        e->y+=4+(type==1?5:0);
        e->timer=pgm_read_byte(sniper_initial_delay+type);
        e->frame=pgm_read_byte(sniper_initial_frame+type);
        e->turns=1;return;
    }
    if(--e->timer)return;
    if(e->turns==1){
        if(type){
            e->timer=8;
            if(++e->frame<3)return;
            if(type==1)e->frame--;
            else{e->y-=14;e->x++;}
        }
        e->attributes|=ENEMY_EXPOSED;
        e->timer=pgm_read_byte(sniper_attack_delay+type);
        e->xf=pgm_read_byte(sniper_burst_count+type);e->turns=2;
    }else if(e->turns==2){
        if(e->xf){e->xf--;e->timer=24;sniper_fire(e,type);}
        else if(!type){e->xf=pgm_read_byte(sniper_burst_count);e->timer=128;}
        else{e->frame=type==1?2:3;e->timer=128;e->turns=3;}
    }else{
        e->attributes&=~ENEMY_EXPOSED;e->timer=8;e->frame--;
        if(!e->frame){e->timer=pgm_read_byte(sniper_hidden_delay+type);e->turns=1;}
        if(type==2&&e->frame==2){e->y+=14;e->x--;}
    }
}
/* Gun movement bytes hold opening progress (vx), eight-hit health (vy),
 * twelve-way aim (xf), and burst count (yf). Destroyed state 3 retains an
 * opaque rock patch until the actor is behind the forward-only camera. */
static uint8_t gun_angle(const JungleEnemy *e){
    JunglePlayer *p=enemy_target(e);
    int16_t dx=(int16_t)p->x-e->x,dy=p->y-e->y;
    uint8_t x=dx<0?-dx:dx,y=dy<0?-dy:dy;
    uint8_t packed=pgm_read_byte(gun_quadrant_aim+(y>>5)*4+(x>>6));
    uint8_t angle=x&32?packed&15:packed>>4;
    if(dx<0)angle=6-angle;
    if(dy<0)angle=12-angle;
    return angle==12?0:angle;
}
static void update_gun(JungleEnemy *e){
    uint16_t x=e->x-jungle_game.camera;
    if(!e->turns){e->xf=6;e->turns=1;return;}
    if(e->turns==1){if(x<240){e->timer=8;e->turns=2;}return;}
    if(e->turns==5){e->frame=3;e->state=0;return;}
    if(e->turns>=3&&x<24){e->turns=5;return;}
    if(--e->timer)return;
    if(e->turns==2){
        e->timer=8;e->frame=3+e->vx++;
        if(e->vx==3){e->attributes|=ENEMY_EXPOSED;e->turns=3;}
    }else if(e->turns==3){
        e->timer=pgm_read_byte(gun_rotation_delay); /* standard rifle strength */
        uint8_t target=gun_angle(e),distance=(target+12-e->xf)%12;
        if(distance)e->xf=(e->xf+(distance<6?1:11))%12;
        e->frame=(e->xf+6)%12+5;
        if(e->xf==target){
            e->yf=pgm_read_byte(gun_burst_count+(e->attributes&3));e->timer=8;e->turns=4;
        }
    }else{
        enemy_fire(e->x+(int8_t)pgm_read_byte(gun_muzzle_x+e->xf),
            e->y+(int8_t)pgm_read_byte(gun_muzzle_y+e->xf),e->xf*2,4);
        e->timer=16;
        if(!--e->yf){e->timer=pgm_read_byte(gun_attack_delay);e->turns=3;}
    }
}
/* Red turrets reuse the gun bytes: vx low = emergence frame, vx high =
 * burst counter, vy = health, xf = aim, yf = attack delay. Only the three
 * original left/up-left aims (6..8) are supported by their graphics/barrel. */
static void update_turret(JungleEnemy *e,uint8_t scroll){
    uint16_t x=e->x-jungle_game.camera;
    if(!e->turns){e->xf=6;e->turns=1;return;}
    if(e->turns==1){if(x+scroll<240){e->timer=1;e->turns=2;}return;}
    if(e->turns==2||e->turns==4){
        if(--e->timer)return;
        e->timer=4;
        e->frame=pgm_read_byte(turret_frames+(uint8_t)e->vx+((e->attributes&1)?4:0));
        if(e->turns==4){if(--e->vx<0)e->state=0;}
        else if(++e->vx==4){
            e->vx|=512;e->yf=40;e->timer=16;e->turns=3;e->attributes|=ENEMY_EXPOSED;
        }
        return;
    }
    if(x<48){e->vx=2;e->timer=1;e->turns=4;e->attributes&=~ENEMY_EXPOSED;return;}
    if(!--e->timer){
        e->timer=16;
        uint8_t target=gun_angle(e),distance=(target+12-e->xf)%12;
        if(distance && ((distance<6 && e->xf<8)||(distance>=6 && e->xf>6))){
            e->xf+=distance<6?1:-1;
            e->frame=pgm_read_byte(turret_frames+2+e->xf);
        }
    }
    if(!--e->yf){
        if(e->vx&0xff00){e->vx-=256;e->yf=16;}
        else{e->vx|=512;e->yf=80;}
        JunglePlayer *p=enemy_target(e);
        if(jungle_game.players==2){
            JunglePlayer *other=p==&jungle_game.player?&jungle_game.player2:&jungle_game.player;
            if(!other->state && other->x<=e->x && other->y<=e->y+32 &&
                (p->state || p->x>e->x || p->y>e->y+32))p=other;
        }
        if(p->x<=e->x && p->y<=e->y+32){
            uint8_t angle=e->xf-6;
            enemy_fire(e->x+(int8_t)pgm_read_byte(turret_muzzle_x+angle),
                e->y+(int8_t)pgm_read_byte(turret_muzzle_y+angle),e->xf*2,5);
        }
    }
}
static uint8_t enemy_vulnerable(const JungleEnemy *e){
    return !(e->attributes&ENEMY_KIND_MASK)||(e->attributes&ENEMY_EXPOSED);
}
static JungleEnemy *free_enemy(uint8_t force){
    for(uint8_t i=0;i<GAME_ENEMIES;i++)if(!jungle_game.enemies[i].state)return &jungle_game.enemies[i];
    if(force)for(uint8_t i=0;i<GAME_ENEMIES;i++){
        uint8_t kind=jungle_game.enemies[i].attributes&ENEMY_KIND_MASK;
        if(kind!=ENEMY_BOSS_GUN && kind!=ENEMY_BOSS_DOOR)return &jungle_game.enemies[i];
    }
    return 0;
}
static void drop_supply(JungleEnemy *e){
    e->attributes=ENEMY_SUPPLY|(e->attributes&7);e->turns=0;e->state=1;
    e->vx=64;e->vy=-768;e->timer=255;e->xf=e->yf=0;
}
static void spawn_extra(uint8_t i){
    uint8_t kind=pgm_read_byte(extra_kinds+i),attr=pgm_read_byte(extra_attributes+i);
    JungleEnemy *e=free_enemy(kind>=16);if(!e)return;
    memset(e,0,sizeof(*e));e->state=1;
    e->x=pgm_read_word(extra_triggers+i)+(kind==3?16:240);e->y=pgm_read_byte(extra_y+i);
    e->timer=32;
    if(kind==2){e->attributes=ENEMY_PILL_BOX|attr;e->frame=0;e->vy=1;}
    else if(kind==3){e->attributes=ENEMY_SUPPLY|ENEMY_EXPOSED|attr;e->turns=128;e->vx=384;}
    else if(kind==16){e->attributes=ENEMY_BOSS_GUN|ENEMY_EXPOSED|attr;e->vy=16;e->frame=attr?38:41;}
    else{e->attributes=ENEMY_BOSS_DOOR|ENEMY_EXPOSED;e->vy=32;}
}
static void update_supply(JungleEnemy *e){
    if(e->turns&128){
        e->x=integrate(e->x,&e->xf,e->vx);
        /* Eight-field steps form a bounded flight wave, in NES coordinates. */
        if(!(++e->yf&3))e->y+=((e->yf>>5)&1)?-4:4;
        if(e->x>=jungle_game.camera+272)e->state=0;
        return;
    }
    if(!e->timer--){e->state=0;return;}
    if(!e->turns){
        e->x=integrate(e->x,&e->xf,e->vx);e->vy+=35;
        e->y=integrate(e->y,&e->yf,e->vy);
        if(e->vy>=0&&JungleCollision(e->x,e->y+8)){e->turns=1;e->y=(e->y&~15)+8;}
    }
    if(e->y>=232){e->state=0;return;}
    for(uint8_t seat=0;seat<jungle_game.players;seat++){
        JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
        int16_t dx=p->x-e->x,dy=p->y-e->y;
        if(p->state||dx<=-14||dx>=14||dy<=-12||dy>=28)continue;
        uint8_t item=e->attributes&7;
        if(item==0)p->rapid=1;
        else if(item==5)p->barrier=900;
        else if(item<=4)p->weapon=item;
        e->state=0;jungle_game.events|=8;return;
    }
}
static void update_pill(JungleEnemy *e){
    if((uint16_t)(e->x-jungle_game.camera)>=240)return;
    if(--e->timer)return;
    e->timer=8;
    if(!e->turns){
        if(++e->frame==2){e->turns=1;e->attributes|=ENEMY_EXPOSED;e->timer=64;}
    }else if(!--e->frame){e->turns=0;e->timer=32;e->attributes&=~ENEMY_EXPOSED;}
}
static void update_boss_gun(JungleEnemy *e){
    if(--e->timer)return;
    e->frame=(e->attributes&1)?38:41;
    if(e->turns){e->turns=0;e->timer=40;return;}
    e->frame++;e->turns=1;e->timer=8;
    uint16_t r=jungle_game.rng;r^=r<<7;r^=r>>9;r^=r<<8;jungle_game.rng=r;
    for(uint8_t i=GAME_FRIENDLY_BULLETS;i<GAME_BULLETS;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        memset(b,0,sizeof(*b));b->active=4;b->x=e->x;b->y=e->y;
        b->vx=-(int16_t)(192+(r&3)*128);b->vy=-512;break;
    }
}
static void update_bridges(void){
    for(uint8_t b=0;b<2;b++){
        uint16_t trigger=(b?1056:768)+16;
        for(uint8_t seat=0;seat<jungle_game.players;seat++){
            JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
            if(!p->state&&p->x>=trigger)jungle_game.bridge_started[b]=1;
        }
        if(jungle_game.bridge_started[b]&&jungle_game.bridge_age[b]<128)jungle_game.bridge_age[b]++;
    }
}
static void update_enemies(uint8_t scroll){
    JungleGame *g=&jungle_game;
    if(g->boss_phase)return;
    while(g->extra_event<EXTRA_EVENTS && g->camera>=pgm_read_word(extra_triggers+g->extra_event))
        spawn_extra(g->extra_event++);
    while(g->event<SOLDIER_EVENTS && g->camera>=pgm_read_word(soldier_triggers+g->event)){
        uint8_t i=g->event++;
        uint16_t trigger=pgm_read_word(soldier_triggers+i);
        spawn_soldier(trigger+240,pgm_read_byte(soldier_spawn_y+i),pgm_read_byte(soldier_spawn_attributes+i));
    }
    while(g->sniper_event<SNIPER_EVENTS && g->camera>=pgm_read_word(sniper_triggers+g->sniper_event)){
        uint8_t i=g->sniper_event++;
        spawn_sniper(pgm_read_word(sniper_triggers+i)+240,
            pgm_read_byte(sniper_spawn_y+i),pgm_read_byte(sniper_spawn_attributes+i));
    }
    while(g->gun_event<GUN_EVENTS && g->camera>=pgm_read_word(gun_triggers+g->gun_event)){
        uint8_t i=g->gun_event++;
        spawn_gun(pgm_read_word(gun_triggers+i)+240,
            pgm_read_byte(gun_spawn_y+i),pgm_read_byte(gun_spawn_attributes+i));
    }
    while(g->turret_event<TURRET_EVENTS && g->camera>=pgm_read_word(turret_triggers+g->turret_event)){
        uint8_t i=g->turret_event++;
        spawn_turret(pgm_read_word(turret_triggers+i)+240,
            pgm_read_byte(turret_spawn_y+i),pgm_read_byte(turret_spawn_attributes+i));
    }
    /* Bounded replacement for bank2's randomized soldier generation scheduler.
     * Original generation is disabled on screen zero. Full PRNG parity is TODO. */
    if(g->camera>=256 && !--g->generation){
        g->generation=96;
        uint16_t x=g->camera+240;
        for(uint8_t y=80;y<224;y+=16){
            if(JungleCollision(x,y)==1){spawn_soldier(x,y-12,0);break;}
        }
    }
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&g->enemies[i];if(!e->state)continue;
        if(e->state==3){if(e->x+20<g->camera)e->state=0;continue;}
        if(e->state==2){
            e->vy+=16;e->y=integrate(e->y,&e->yf,e->vy);
            if(!--e->timer)e->state=0;
            continue;
        }
        if(e->x>JUNGLE_NES_WIDTH-4 || e->x+20<g->camera){e->state=0;continue;}
        uint8_t kind=e->attributes&ENEMY_KIND_MASK;
        if(kind==ENEMY_SUPPLY){update_supply(e);continue;}
        if(kind==ENEMY_PILL_BOX)update_pill(e);
        else if(kind==ENEMY_BOSS_GUN)update_boss_gun(e);
        else if(kind==ENEMY_BOSS_DOOR)continue;
        else if(kind==ENEMY_RED_TURRET)update_turret(e,scroll);
        else if((e->attributes&ENEMY_KIND_MASK)==ENEMY_ROTATING_GUN)update_gun(e);
        else if((e->attributes&ENEMY_KIND_MASK)==ENEMY_SNIPER)update_sniper(e);
        else{
        if(++e->frame==48)e->frame=0;
        uint16_t next=integrate(e->x,&e->xf,e->vx);
        uint8_t floor=JungleCollision(next,e->y+16);
        if(!e->vy && !floor){
            if((e->attributes&2)&&e->turns<2){
                e->turns++;e->vx=e->vx<0?320:-256;
            }else e->vy=-512; /* first original soldier ledge-jump preset */
        }
        if(e->vy){
            if(e->vy>=0 && floor==1){e->y=(e->y&~15)+4;e->vy=0;}
            else{e->vy+=16;e->y=integrate(e->y,&e->yf,e->vy);}
        }
        if(JungleCollision(next,e->y)==3)e->vx=-e->vx;
        else e->x=next;
        if(e->x>JUNGLE_NES_WIDTH-4 || e->x+20<g->camera || e->y>=224 || floor==2){e->state=0;continue;}
        }
        for(uint8_t seat=0;seat<g->players;seat++){
            JunglePlayer *p=seat?&g->player2:&g->player;
            int16_t dx=(int16_t)p->x-e->x,dy=p->y-e->y;
            if(!p->state && !p->invincible && dx>-12&&dx<12&&dy>-20&&dy<20 &&
                enemy_vulnerable(e) && !JungleEnemyIsBackground(e))kill_player(p);
        }
    }
}
static void update_bullets(void){
    JungleGame *g=&jungle_game;
    for(uint8_t i=0;i<GAME_BULLETS;i++){
        JungleBullet *b=&g->bullets[i];if(!b->active)continue;
        if(b->active==4)b->vy+=24;
        b->x=integrate(b->x,&b->xf,b->vx);b->y=integrate(b->y,&b->yf,b->vy);
        if(b->x<g->camera || b->x>=g->camera+256 || b->y<0 || b->y>=224){b->active=0;continue;}
        if(b->active==2||b->active==4){
            for(uint8_t seat=0;seat<g->players && b->active;seat++){
            JunglePlayer *p=seat?&g->player2:&g->player;
            if(p->state||p->invincible)continue;
            int16_t dx=(int16_t)b->x-p->x,dy=b->y-p->y;
            uint8_t prone=!p->jump&&!p->edge&&((seat?g->old_pad2:g->old_pad)&15)==DOWN;
            if(prone&&p->water)continue;
            uint8_t hit=prone?(dx>-12&&dx<12&&dy>0&&dy<8):
                (dx>-6&&dx<6&&dy>(p->jump?-12:-24)&&dy<(p->jump?12:8));
            if(hit){b->active=0;kill_player(p);}
            }
            continue;
        }
        for(uint8_t j=0;j<GAME_ENEMIES;j++){
            JungleEnemy *e=&g->enemies[j];if(e->state!=1||!enemy_vulnerable(e))continue;
            int16_t dx=(int16_t)b->x-e->x;
            if((uint16_t)(dx+15)>=31)continue;
            int16_t dy=b->y-e->y;
            if((uint16_t)(dy+23)>=39)continue;
            uint8_t gun=JungleEnemyIsBackground(e);
            uint8_t kind=e->attributes&ENEMY_KIND_MASK;
            if(kind==ENEMY_SUPPLY && !(e->turns&128))continue;
            if(gun?(dx>-16&&dx<16&&dy>-(kind==ENEMY_BOSS_DOOR?24:12)&&dy<16):(dx>-10&&dx<10&&dy>-18&&dy<14)){
                uint8_t damage=b->active==6?4:(b->active==5?2:1);b->active=0;
                if(kind==ENEMY_SUPPLY){drop_supply(e);continue;}
                if(gun){
                    e->vy-=damage;if(e->vy>0)break;
                    if(kind==ENEMY_PILL_BOX){
                        JungleEnemy *s=free_enemy(0);
                        if(s){*s=*e;drop_supply(s);}
                        e->state=3;e->frame=22;
                    }else if(kind==ENEMY_BOSS_DOOR){
                        memset(g->enemies,0,sizeof(g->enemies));memset(g->bullets,0,sizeof(g->bullets));
                        g->boss_phase=1;g->boss_timer=0;g->events|=16;
                    }else{
                        e->state=3;e->frame=kind==ENEMY_BOSS_GUN?((e->attributes&1)?40:43):22+(kind==ENEMY_RED_TURRET?(e->attributes&1):0);
                    }
                }
                else{e->state=2;e->timer=16;e->vy=-512;}
                g->kills++;g->events|=2;break;
            }
        }
    }
}
void JungleGameTickPair(uint8_t pad,uint8_t pad2){
    JungleGame *g=&jungle_game;
    g->events=0;
    uint8_t pressed=pad&~g->old_pad;g->old_pad=pad;
    uint8_t pressed2=pad2&~g->old_pad2;g->old_pad2=pad2;
    if((g->players==1&&(pressed&SELECT)) || (((pressed|pressed2)&START)&&(g->boss_phase==9 || (g->player.state==2 && (g->players==1||g->player2.state==2))))){
        uint8_t players=g->players;JungleGameStart(players);g->old_pad=pad;g->old_pad2=pad2;return;
    }
    if((pressed|pressed2)&START)g->paused^=1;
    if(g->paused||g->boss_phase==9)return;
    g->ticks++;
    uint16_t before=g->camera;
    update_player(&g->player,pad,pressed);
    if(g->players==2)update_player(&g->player2,pad2,pressed2);
    update_camera();update_bridges();update_enemies(g->camera-before);update_bullets();
    if(g->boss_phase && g->boss_phase<8 && ++g->boss_timer==8){g->boss_timer=0;g->boss_phase++;}
    if(g->boss_phase==8 && g->reached_end)g->boss_phase=9;
}
void JungleGameTick(uint8_t pad){JungleGameTickPair(pad,0);}
uint8_t JunglePlayerPose(const JunglePlayer *p,uint8_t pad){
    if(p->state)return 0x0c;
    if(p->jump)return 0x08+((p->animation/5)&1);
    if(!p->moving && !p->edge){
        if((pad&15)==DOWN)return 0x17;
        if((pad&15)==UP)return 0x16;
        return 0x0f;
    }
    uint8_t frame=(p->animation>>3)%6;
    if(p->aim==1||p->aim==8)return 0x10+frame%3;
    if(p->aim==3||p->aim==6)return 0x13+frame%3;
    return (const uint8_t[]){2,3,4,5,3,6}[frame];
}
uint8_t JunglePlayerSprite(const JungleGame *g){return JunglePlayerPose(&g->player,g->old_pad);}
uint8_t JungleEnemySprite(const JungleEnemy *e){
    if(JungleEnemyIsBackground(e))return 128+e->frame;
    if((e->attributes&ENEMY_KIND_MASK)==ENEMY_SUPPLY){
        static const uint8_t items[6] PROGMEM={0x33,0x34,0x31,0x2f,0x32,0x30};
        return (e->turns&128)?0x4d:pgm_read_byte(items+(e->attributes&7)%6);
    }
    if((e->attributes&ENEMY_KIND_MASK)==ENEMY_SNIPER)
        return pgm_read_byte(sniper_sprite_codes+((e->attributes&3)==2?7:0)+(e->state==2?6:e->frame));
    static const uint8_t walking[6] PROGMEM={0x3b,0x3c,0x3d,0x3f,0x3c,0x3e};
    return e->state==2?0x27:pgm_read_byte(walking+((e->frame>>3)%6));
}
