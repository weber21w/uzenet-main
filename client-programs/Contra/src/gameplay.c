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
#ifdef JUNGLE_HOST
uint8_t jungle_oracle,jungle_oracle_random,jungle_oracle_frame,jungle_oracle_scratch;
#define SCRATCH (jungle_oracle?jungle_oracle_scratch:(uint8_t)(jungle_game.rng>>8))
#define RANDOM_NUM (jungle_oracle?jungle_oracle_random:(uint8_t)jungle_game.rng)
#define FRAME_COUNTER (jungle_oracle?jungle_oracle_frame:(uint8_t)jungle_game.ticks)
#else
#define SCRATCH ((uint8_t)(jungle_game.rng>>8))
#define RANDOM_NUM ((uint8_t)jungle_game.rng)
#define FRAME_COUNTER ((uint8_t)jungle_game.ticks)
#endif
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

/* Bank6 S velocity tables at $b8ba/$b90a; Y is X rotated eight steps. */
static const int16_t spread_velocity[2][9] PROGMEM={
    {0,147,291,426,543,636,708,753,765},
    {0,171,339,497,633,742,826,878,892}};
static int16_t __attribute__((noinline)) spread_component(uint8_t angle,uint8_t rapid){
    uint8_t index=angle&15;if(index>8)index=16-index;
    int16_t velocity=pgm_read_word(&spread_velocity[rapid][index]);
    return angle&16?-velocity:velocity;
}
static const uint8_t spread_aim[12] PROGMEM={0,4,8,12,8,24,20,24,28,0,0,16};

uint8_t JungleCollision(uint16_t x,int16_t y){
    if(jungle_game.boss_phase && x>=3200 && x<3328 && y>=144 && y<208){
        uint8_t cell=((x-3200)>>5)*2+(y>=176);
        if(cell<jungle_game.boss_phase)return y>=192 && x>=3232; /* tunnel floor */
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
    p->x=jungle_game.camera+(p==&jungle_game.player?48:80);p->y=32;p->jump=1;
    p->invincible=128;p->aim=2;
}
void JungleGameStart(uint8_t players){
    memset(&jungle_game,0,sizeof(jungle_game));
    jungle_game.lives=2;                  /* in reserve, as on the NES */
    jungle_game.players=players==2?2:1;jungle_game.lives2=2;
    jungle_game.rng=0xace1;
    /* The NES arms the generator while the player is still being placed. */
    jungle_game.gen_routine=1;jungle_game.generation=144;
    spawn_player(&jungle_game.player);
    if(jungle_game.players==2)spawn_player(&jungle_game.player2);
    else jungle_game.player2.state=2;
}
void JungleGameInit(void){JungleGameStart(1);}
static void kill_player(JunglePlayer *p){
    if(p->state)return;
    p->state=1;p->timer=0;p->vy=-640;p->jump=p->edge=p->water=0;
    jungle_game.deaths++;
    jungle_game.events|=4;
}
static uint8_t can_drop(JunglePlayer *p){
    int16_t y=(p->y+32)&~15;
    while(y<224){if(JungleCollision(p->x,y))return 1;y+=16;}
    return 0;
}
static void land(JunglePlayer *p,uint8_t code){
    p->y=(p->y&~15)+4;p->vy=0;p->jump=p->edge=p->fall_freeze=0;
    p->water=0;p->animation=0;
    (void)code; /* Water entry starts with the next grounded ledge check. */
    /* The original jump coefficient is deliberately retained on landing. */
}
/* Bank7 collision codes 0 (soldier/bullet), 2 (item), 5 (mortar).
 * Each rectangle is relative to the enemy, selected by the player's pose. */
static uint8_t player_collision(const JunglePlayer *p,uint16_t x,int16_t y,uint8_t pad,uint8_t code){
    static const int8_t boxes[4][4][4] PROGMEM={
        {{-9,-15,18,40},{-8,-22,16,30},{-15,-12,30,13},{-8,-13,16,36}},
        {{-13,-8,26,26},{-11,-15,22,18},{-19,-20,38,16},{-11,-22,22,43}},
        {{-8,-3,16,16},{-7,-11,14,14},{-14,-15,28,6},{-7,-18,14,35}},
        {{-7,-2,20,20},{-6,-10,12,12},{-12,-13,24,4},{-5,-16,10,31}}};
    if(p->state || (p->water && (pad&DOWN)))return 0;
    uint8_t pose=p->water?0:p->jump?1:(!p->edge && (pad&15)==DOWN)?2:3;
    const int8_t *box=boxes[code][pose];
    return (uint16_t)(p->x-x-(int8_t)pgm_read_byte(box))<pgm_read_byte(box+2) &&
        (uint16_t)(p->y-y-(int8_t)pgm_read_byte(box+1))<pgm_read_byte(box+3);
}
/* F shots circle a moving center. active holds 16, the direction of turn
 * (32 = left), and the sixteen-step phase; x/y are always the drawn point. */
static int8_t swirl(uint8_t phase){
    static const int8_t amounts[16] PROGMEM={-15,-14,-11,-6,0,6,11,14,15,14,11,6,0,-6,-11,-14};
    return (int8_t)pgm_read_byte(amounts+(phase&15));
}
static uint8_t fire_bullet(JunglePlayer *p){
    uint8_t direction=p->aim;
    if(p->jump && (direction==4||direction==5))direction=11;
    uint8_t first=p==&jungle_game.player?0:GAME_PLAYER_SLOTS;
    static const int8_t fan[5] PROGMEM={0,1,-1,2,-2};
    uint8_t emitted=0,wanted=p->weapon==3?5:p->weapon==4?4:1;
    uint8_t cap=(p->weapon==1 || p->weapon==3)?GAME_PLAYER_SLOTS:GAME_PLAYER_BULLETS;
    /* Solo M and S use otherwise inactive second-seat slots: six and ten. */
    if(jungle_game.players==1){
        if(p->weapon==1)cap=6;
        else if(p->weapon==3)cap=GAME_FRIENDLY_BULLETS;
    }
    for(uint8_t i=first;i<first+cap;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        /* The NES leaves a slot's old position fraction in place. */
        b->active=1;
        b->x=p->x+(int8_t)pgm_read_byte(&bullet_origin[!!p->jump][direction*2]);
        b->y=p->y+(int8_t)pgm_read_byte(&bullet_origin[!!p->jump][direction*2+1]);
        if(p->weapon==3){
            uint8_t angle=(pgm_read_byte(spread_aim+direction)+(int8_t)pgm_read_byte(fan+emitted))&31;
            b->vx=spread_component(angle,!!p->rapid);
            b->vy=spread_component(angle+24,!!p->rapid);
        }else{
            b->vx=pgm_read_word(bullet_dx+direction);
            b->vy=pgm_read_word(bullet_dy+direction);
            if(p->rapid||p->weapon==4){b->vx+=b->vx/3;b->vy+=b->vy/3;}
        }
        /* Four beam pieces leave the gun 1, 4, 7 and 10 fields later; 6 to
         * 15 count down to 5, a flying piece. */
        if(p->weapon==4)b->active=6+emitted*3;
        else if(p->weapon==2){
            static const uint8_t phases[12] PROGMEM={12,14,0,2,0,8,6,8,10,12,12,4};
            b->vx/=2;b->vy/=2;b->xf=b->yf=0;
            uint8_t phase=pgm_read_byte(phases+direction),left=0,radius=b->vx&&b->vy?11:16;
            if(direction>=5&&direction!=10)left=32;
            if(b->vx)b->x+=b->vx<0?-radius:radius;
            if(b->vy)b->y+=b->vy<0?-radius:radius;
            uint8_t last=phase+(left?1:-1);
            b->x+=swirl(last);b->y+=swirl(last-4);
            b->active=16|left|phase;
        }
        if(!p->water || (p->water&12)==4)p->timer=16; /* recoil, see JunglePlayerPose */
        b->active|=128; /* Original bullet routine 0 initializes without moving. */
        jungle_game.shots++;jungle_game.events|=1;
        if(++emitted==wanted)return emitted;
    }
    return emitted;
}
/* Walls and screen edges don't stop the players once the game walks them. */
static uint8_t auto_walk(void){return jungle_game.boss_phase==8 && jungle_game.gen_screen>1;}
/* Moves one pixel and returns 1 if that scrolls the screen. Only a living
 * player scrolls, and two players must both leave room behind them. */
static uint8_t walk(JunglePlayer *p,int8_t dx){
    JungleGame *g=&jungle_game;
    if(auto_walk()){p->x+=dx;return 0;}
    int16_t test_x=p->x+(dx>0?8:-8);
    if(JungleCollision(test_x,p->y)==3 || JungleCollision(test_x,p->y-10)==3)return 0;
    uint16_t x=p->x-g->camera;
    if(dx<0){if(x>=26)p->x--;return 0;}
    /* The open tunnel stays out of reach until the game takes over. */
    if(x>=(g->camera==JUNGLE_CAMERA_MAX?144:230))return 0;
    if(!p->state && g->camera<=JUNGLE_CAMERA_MAX-96){
        JunglePlayer *other=p==&g->player?&g->player2:&g->player;
        uint8_t two=g->players==2 && other->state!=2;
        if(x>=(two?176:128)){
            if(two && (uint16_t)(other->x-g->camera)<33)return 0;
            g->scrolling=1;p->x++;return 1;
        }
    }
    p->x++;return 0;
}
static void update_player(JunglePlayer *p,uint8_t pad,uint8_t pressed){
    JungleGame *g=&jungle_game;
    if(p->x>=JUNGLE_NES_WIDTH)return; /* through the tunnel */
    if(p->state){
        if(p->state==2)return;
        if(!p->timer){
            /* Thrown back until landing or leaving the screen; water does not
             * stop the fall. The body then lies still for about a second. */
            if(p->vy>=512){
                uint8_t code=JungleCollision(p->x,p->y+16);
                if(code&1)p->y=(p->y&~15)+4;
                if((code&1)||p->y>=256)p->timer=65;
            }
            p->vy+=35;p->y=integrate(p->y,&p->fraction,p->vy);
            walk(p,p->aim>=5?1:-1);
        }else if(!--p->timer){
            uint8_t *lives=p==&g->player?&g->lives:&g->lives2;
            if(*lives){(*lives)--;spawn_player(p);}
            else p->state=2;
        }
        return;
    }
    if(p->barrier){p->barrier--;p->invincible=2;}
    if(p->invincible)p->invincible--;
    uint8_t direction=pad&15;
    p->aim=pgm_read_byte(aim_table+(p->facing?16:0)+direction);
    if(p->aim<4)p->facing=0;else if(p->aim>5)p->facing=1;
    uint8_t support=JungleCollision(p->x,p->y+16);
    if(!p->jump&&!p->edge&&!p->water){
        if(!support){p->edge=p->facing?0x41:0x21;p->fall_freeze=p->y+20;}
        else if(support==2)p->water=1;
    }
    /* Aiming down in the water hides the player, who cannot shoot then. */
    uint8_t ducked=p->water && p->aim>=3 && p->aim<=6;
    if(ducked){
    }else if(p->weapon==1){
        if(pad&FIRE){
            ++p->reload;
            if((p->reload&15)>=(p->reload<96?8:15)){
                p->reload=p->reload<96?(p->reload+16)&240:0;
                if(!fire_bullet(p))p->reload=7;
            }
        }else{
            p->reload&=15;if(p->reload<7)p->reload++;
        }
    }else if(p->weapon==4 && (pad&FIRE)){
        /* A press restarts the laser; holding repeats it once it is gone. */
        JungleBullet *b=&g->bullets[p==&g->player?0:GAME_PLAYER_SLOTS];
        uint8_t busy=0;
        for(uint8_t i=0;i<4;i++,b++){
            if(pressed&FIRE)b->active=0;
            busy|=b->active;
        }
        if(!busy)fire_bullet(p);
    }else if(pressed&FIRE)fire_bullet(p);
    int8_t dx=0;uint8_t walking=0;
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
        }else if(!auto_walk() && JungleCollision(p->x,p->y-10)==3)p->vy=0;
        if(!landed){p->vy+=35;p->y=integrate(p->y,&p->fraction,p->vy);}
        if(pad&(LEFT|RIGHT))jump_code=(jump_code&0x9f)|((pad&LEFT)?0x40:0x20);
        dx=(jump_code&0x40)?-1:((jump_code&0x20)?1:0);
        if(!landed)p->jump=jump_code;
    }else if((pressed&JUMP)&&!p->water){
        if(direction==DOWN){
            if(can_drop(p)){p->edge=0x81;p->fall_freeze=p->y+20;}
        }else{
            p->jump=p->facing?0x91:0x11;
            p->vy=(int16_t)0xfbf0;p->water=0;p->animation=0;
        }
    }else{
        dx=(pad&RIGHT)?1:((pad&LEFT)?-1:0);
        if(p->water&&(pad&DOWN))dx=0;
        walking=dx;
    }
    /* Water sprites lock the following field, after this field's X movement. */
    if(p->water&128)dx=0;
    uint8_t scrolled=dx?walk(p,dx):0;
    /* Bank2 water sprites also drive entry/exit position and motion locks. */
    if(p->water){
        if(!(p->water&4)){
            if(!(p->water&16)){
                p->water|=0x90|(p->facing?2:0);p->timer=16;p->y+=16;
            }
            if(p->timer)p->timer--;
            else p->water=(p->water|4)&127;
        }else if(p->water&8){
            if(p->timer)p->timer--;
            else{p->water=0;p->y-=16;p->animation=0;}
        }else{
            /* The NES tests shore collision before committing field scroll. */
            uint16_t x=p->x;
            if(scrolled)x--;
            if(JungleCollision(x,p->y)!=2){
                p->water=(p->water&~2)|0x88|(p->facing?2:0);p->timer=12;
            }else if(p->timer)p->timer--;
        }
    }
    /* Falls off a ledge show one still picture and landing shows another. */
    p->moving=walking;
    if(walking||p->jump){if(++p->animation==241)p->animation=1;}
    /* Recoil: for 15 fields a running player holds the gun out. */
    if(p->timer && !p->water)p->timer--;
    if(p->y>=232)kill_player(p);
}
static void update_camera(void){
    JungleGame *g=&jungle_game;
    /* Once triggered, the NES scrolls by itself to show the boss. */
    uint8_t boss=g->camera>JUNGLE_CAMERA_MAX-96;
    if(g->scrolling || (boss && g->camera<JUNGLE_CAMERA_MAX)){
        g->scrolling=0;g->camera++;
        for(JunglePlayer *p=&g->player;;p=&g->player2){
            if(p->x<g->camera+25)p->x=g->camera+25;
            if(p==&g->player2)break;
        }
    }
    uint16_t lead=g->player.x;
    if(g->players==2 && g->player2.state!=2 && (g->player.state==2 || g->player2.x>lead))lead=g->player2.x;
    g->reached_end=lead>=JUNGLE_NES_WIDTH-26;
}
static JunglePlayer *enemy_target(const JungleEnemy *e){
    JungleGame *g=&jungle_game;JunglePlayer *a=&g->player,*b=&g->player2;
    if(g->players!=2 || b->state)return a;
    if(a->state)return b;
    int16_t ax=(int16_t)a->x-e->x,bx=(int16_t)b->x-e->x;
    return (bx<0?-bx:bx)<(ax<0?-ax:ax)?b:a;
}
/* Strongest weapon among the players still in the game: rifle 0, F 1,
 * M and L 2, S 3. Enemies turn, reload and appear faster as it rises. */
/* Read once per field, so a weapon picked up counts from the next one. */
static uint8_t strength_now;
static uint8_t weapon_strength(void){
    static const uint8_t strength[8] PROGMEM={0,2,1,3,2,0,0,0};
    uint8_t best=0;
    for(uint8_t seat=0;seat<jungle_game.players;seat++){
        const JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
        uint8_t v=pgm_read_byte(strength+(p->weapon&7));
        if(p->state!=2 && v>best)best=v;
    }
    return best;
}
/* The NES shares sixteen slots between enemies, their shots, bridges and
 * explosions, filled and run from the highest down. A shot placed above its
 * shooter's slot has missed its turn and starts one field later. */
static uint8_t slot_of(uint8_t id){
    uint8_t s=15;
    while(jungle_game.slots[s]!=id)if(!s--)break;
    return s;
}
static uint8_t slot_empty(uint8_t id){
    JungleGame *g=&jungle_game;
    if(!id)return 1;
    if(id>=12)return 0;
    return id>=8?!g->bullets[GAME_FRIENDLY_BULLETS-8+id].active:!g->enemies[id-1].state;
}
/* Returns the slot, or 255 when the NES would have had no room. */
static uint8_t claim_slot(uint8_t s,uint8_t id){
    uint8_t *slots=jungle_game.slots;
    uint8_t old=slot_of(id);
    if(old<16 && id<128)slots[old]=0;
    do if(slot_empty(slots[s])){slots[s]=id;break;}while(s--);
    return s;
}
static void claim_blast(const uint8_t source,uint8_t fields){
    uint8_t s=claim_slot(15,128+fields);
    if(s<16 && s>slot_of(source))jungle_game.slots[s]++;
}
static void update_slots(void){
    JungleGame *g=&jungle_game;
    for(uint8_t s=0;s<16;s++){
        uint8_t id=g->slots[s];
        if(id&128)id=id==129?0:id-1;
        else if(slot_empty(id))id=0;
        else if(id<8 && g->enemies[id-1].state>1)
            id=JungleEnemyIsBackground(&g->enemies[id-1])?171:177;
        g->slots[s]=id;
    }
}
static JungleEnemy *free_enemy(uint8_t force){
    for(uint8_t i=0;i<GAME_ENEMIES;i++)if(!jungle_game.enemies[i].state)return &jungle_game.enemies[i];
    if(force)for(uint8_t i=0;i<GAME_ENEMIES;i++){
        uint8_t kind=jungle_game.enemies[i].attributes&ENEMY_KIND_MASK;
        if(kind!=ENEMY_BOSS_GUN && kind!=ENEMY_BOSS_DOOR)return &jungle_game.enemies[i];
    }
    return 0;
}
static uint8_t enemy_id(const JungleEnemy *e){return e-jungle_game.enemies+1;}
static JungleEnemy *place_enemy(uint8_t force,uint16_t x,uint8_t y,uint8_t attributes){
    JungleEnemy *e=free_enemy(force);
    if(!e || claim_slot(15,enemy_id(e))>15)return 0;
    memset(e,0,sizeof(*e));e->state=1;e->x=x;e->y=y;e->attributes=attributes;
    return e;
}
static void spawn_soldier(uint16_t x,uint8_t y,uint8_t attributes){
    JungleEnemy *e=place_enemy(0,x,y-4,attributes);
    if(e){e->turns=129;e->timer=1;}
}
static void spawn_sniper(uint16_t x,uint8_t y,uint8_t attributes){
    JungleEnemy *e=place_enemy(0,x,y,ENEMY_SNIPER|attributes);
    if(e)e->vx=-256;
}
static void spawn_gun(uint16_t x,uint8_t y,uint8_t attributes){
    JungleEnemy *e=place_enemy(0,x,y,ENEMY_ROTATING_GUN|attributes);
    if(e){e->vy=8;e->frame=3;}
}
static void spawn_turret(uint16_t x,uint8_t y,uint8_t attributes){
    JungleEnemy *e=place_enemy(0,x,y,ENEMY_RED_TURRET|attributes);
    if(e){e->vy=8;e->frame=22+(attributes&1);}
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
/* 64 marks a shot that waits one field for its NES slot to come round. */
static uint8_t place_shot(const JungleEnemy *e,uint8_t i,uint8_t kind){
    JungleBullet *b=&jungle_game.bullets[i];
    uint8_t s=claim_slot(15,i-GAME_FRIENDLY_BULLETS+8);
    if(s>15)return 0;
    memset(b,0,sizeof(*b));
    b->active=128|kind|(s>slot_of(enemy_id(e))?64:0);
    return 1;
}
/* Enemies hold fire, and no soldiers arrive, while every player is down or
 * flashing after a respawn. The barrier item doesn't stop them. */
static uint8_t enemies_attack(void){
    JungleGame *g=&jungle_game;
    for(uint8_t seat=0;seat<g->players;seat++){
        JunglePlayer *p=seat?&g->player2:&g->player;
        if(!p->state && (!p->invincible||p->barrier))return 1;
    }
    return 0;
}
static uint8_t enemy_fire(const JungleEnemy *e,uint16_t x,int16_t y,uint8_t angle,uint8_t speed){
    static const uint8_t components[14] PROGMEM={
        0,255,66,247,128,221,181,181,221,128,247,66,255,0};
    if(!enemies_attack())return 0;
    for(uint8_t i=GAME_FRIENDLY_BULLETS;i<GAME_BULLETS;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        if(!place_shot(e,i,2))return 0;
        b->x=x;b->y=y;
        uint8_t direction=angle;
        if(direction>=12)direction-=12;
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
    uint8_t angle=sniper_angle(e,type),folded=angle+6;
    if(folded>=24)folded-=24;
    if(folded>=12)folded=24-folded;
    uint8_t muzzle=folded<5?0:(folded<8?1:2);
    if(type!=1)e->frame=pgm_read_byte(sniper_aim_frames+muzzle);
    e->vx=enemy_target(e)->x<e->x?-256:256;
    int8_t offset=(int8_t)pgm_read_byte(sniper_muzzle_x+muzzle);
    if(enemy_fire(e,e->x+(e->vx<0?offset:-offset),e->y+(int8_t)pgm_read_byte(sniper_muzzle_y+muzzle),
        angle,pgm_read_byte(sniper_speed+type)))e->yf=6;
}
static void update_sniper(JungleEnemy *e,uint8_t scroll){
    uint8_t type=e->attributes&3;
    if(e->yf)e->yf--;
    if(!e->turns){
        /* This initializer skips the field's scroll. */
        e->x+=scroll;e->y+=4+(type==1?5:0);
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
    /* With nobody alive, guns turn to the bottom middle of the screen. */
    if(p->state){dx=jungle_game.camera+128-e->x;dy=255-e->y;}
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
        e->timer=pgm_read_byte(gun_rotation_delay+strength_now);
        uint8_t target=gun_angle(e),distance=target+12-e->xf;
        if(distance>=12)distance-=12;
        if(distance){e->xf+=distance<6?1:11;if(e->xf>=12)e->xf-=12;}
        uint8_t frame=e->xf+6;if(frame>=12)frame-=12;
        e->frame=frame+5;
        if(e->xf==target){
            e->yf=pgm_read_byte(gun_burst_count+(e->attributes&3));e->timer=8;e->turns=4;
        }
    }else{
        enemy_fire(e,e->x+(int8_t)pgm_read_byte(gun_muzzle_x+e->xf),
            e->y+(int8_t)pgm_read_byte(gun_muzzle_y+e->xf),e->xf*2,4);
        e->timer=16;
        if(!--e->yf){e->timer=pgm_read_byte(gun_attack_delay+strength_now);e->turns=3;}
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
        uint8_t target=gun_angle(e),distance=target+12-e->xf;
        if(distance>=12)distance-=12;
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
            enemy_fire(e,e->x-1+(int8_t)pgm_read_byte(turret_muzzle_x+angle),
                e->y+(int8_t)pgm_read_byte(turret_muzzle_y+angle),e->xf*2,5);
        }
    }
}
static uint8_t enemy_vulnerable(const JungleEnemy *e){
    return (e->attributes&ENEMY_KIND_MASK)?(e->attributes&ENEMY_EXPOSED):!(e->turns&128);
}
static void drop_supply(JungleEnemy *e){
    e->attributes=ENEMY_SUPPLY|(e->attributes&7);e->turns=2;e->state=1;
    e->vx=128;e->vy=-768;e->timer=0;e->xf=e->yf=0;
}
static void spawn_extra(uint8_t i){
    uint8_t kind=pgm_read_byte(extra_kinds+i),attr=pgm_read_byte(extra_attributes+i);
    JungleEnemy *e=place_enemy(kind>=16,pgm_read_word(extra_triggers+i)+240,pgm_read_byte(extra_y+i),0);
    if(!e)return;
    e->timer=32;
    if(kind==2){e->attributes=ENEMY_PILL_BOX|attr;e->frame=0;e->vy=1;e->turns=0;}
    else if(kind==3){e->attributes=ENEMY_SUPPLY|ENEMY_EXPOSED|attr;e->turns=129;e->vx=384;}
    else if(kind==16){e->attributes=ENEMY_BOSS_GUN|ENEMY_EXPOSED|attr;e->timer=33;e->vy=16;e->frame=attr?38:41;}
    else{e->attributes=ENEMY_BOSS_DOOR|ENEMY_EXPOSED;e->vy=32;}
}
static void update_supply(JungleEnemy *e,uint8_t scroll){
    if(e->turns&128){
        if(e->turns==131){
            uint8_t xf=e->xf,yf=e->yf;claim_blast(enemy_id(e),42);drop_supply(e);e->xf=xf;e->yf=yf;e->x+=scroll;return;
        }
        if(e->turns==129){
            e->frame=e->y;e->y+=32;e->x=jungle_game.camera+16;e->turns=128;return;
        }
        e->vy-=2*(e->y-e->frame);
        e->x=integrate(e->x,&e->xf,e->vx);
        e->y=integrate(e->y,&e->yf,e->vy);
        if(e->x>=jungle_game.camera+256)e->state=0;
        return;
    }
    /* The NES item initializer doesn't subtract this field's screen scroll. */
    if(e->turns==3){e->turns=2;return;}
    if(e->turns==2){e->x+=scroll;e->turns=0;return;}
    if(e->turns){if(!JungleCollision(e->x,e->y+8))e->turns=0;}
    else{
        e->x=integrate(e->x,&e->xf,e->vx);
        e->y=integrate(e->y,&e->yf,e->vy);
        if(e->y>=32 && e->vy>=0&&JungleCollision(e->x,e->y+8)){
            e->turns=1;e->y=(e->y&~15)+10;e->vx=e->vy=0;
        }else{
            uint16_t x=e->x-jungle_game.camera;
            if((e->vx>=0 && x>=232)||(e->vx<0 && x<24)||
                JungleCollision(e->x+(e->vx<0?-10:10),e->y)==3)e->vx=-e->vx;
            e->vy+=16;
        }
    }
    if(e->y>=232){e->state=0;return;}
    for(uint8_t seat=0;seat<jungle_game.players;seat++){
        JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
        uint8_t pad=seat?jungle_game.old_pad2:jungle_game.old_pad;
        if(!player_collision(p,e->x,e->y,pad,1))continue;
        uint8_t item=e->attributes&7;
        if(item==0)p->rapid=1;
        else if(item==5)p->barrier=900;
        else if(item<=4){
            if(p->weapon!=item){p->rapid=0;p->reload=item==1?7:0;}
            p->weapon=item;
        }
        e->state=0;jungle_game.events|=8;return;
    }
}
static void update_pill(JungleEnemy *e,uint8_t scroll){
    if(!e->turns){e->x+=scroll;e->turns=1;return;}
    uint16_t x=e->x-jungle_game.camera;
    if(x>=240)return;
    if(x<24){if(e->turns==7)e->state=0;e->turns=7;return;}
    if(--e->timer)return;
    e->timer=8;
    switch(e->turns){
        case 1:e->turns=2;break;
        case 2:e->frame=1;e->turns=3;break;
        case 3:e->frame=2;e->attributes|=ENEMY_EXPOSED;e->timer=64;e->turns=4;break;
        case 4:e->turns=5;break;
        case 5:e->frame=1;e->turns=6;break;
        default:e->frame=0;e->attributes&=~ENEMY_EXPOSED;e->timer=64;e->turns=1;break;
    }
}
static void update_boss_gun(JungleEnemy *e){
    if(--e->timer)return;
    e->frame=(e->attributes&1)?38:41;
    if(e->turns){e->turns=0;e->timer=40;return;}
    e->frame++;e->turns=1;e->timer=8;
    /* Cannonballs leave up and to the left at one of four speeds. */
    static const uint8_t speed_x[4] PROGMEM={165,20,102,157},speed_y[4] PROGMEM={96,160,208,240};
    uint8_t r=RANDOM_NUM&3;
    for(uint8_t i=GAME_FRIENDLY_BULLETS;i<GAME_BULLETS;i++){
        JungleBullet *b=&jungle_game.bullets[i];if(b->active)continue;
        if(!place_shot(e,i,4))return;
        b->x=e->x-7;b->y=e->y;
        b->vx=-(int16_t)(pgm_read_byte(speed_x+r)+(r?256:0));b->vy=-(int16_t)pgm_read_byte(speed_y+r);break;
    }
}
static void update_bridges(void){
    for(uint8_t b=0;b<2;b++){
        uint16_t center=(b?1056:768)+16;
        for(uint8_t seat=0;seat<jungle_game.players;seat++){
            JunglePlayer *p=seat?&jungle_game.player2:&jungle_game.player;
            if(!jungle_game.bridge_started[b] && !p->state &&
                (uint16_t)(p->x-center+23)<47)jungle_game.bridge_started[b]=6;
        }
        if(!jungle_game.bridge_started[b]){
            if(jungle_game.camera>=center-240 && slot_of(12+b)>15)claim_slot(15,12+b);
            continue;
        }
        /* First support clears five fields after activation, then every 56.
         * Keep bridge_age in 32-unit section steps for the compositor ABI. */
        uint8_t left=--jungle_game.bridge_started[b];
        if(jungle_game.bridge_age[b]==128 && left==5){
            /* All gone: give up the slot and stay finished. */
            uint8_t s=slot_of(12+b);
            if(s<16)jungle_game.slots[s]=0;
            jungle_game.bridge_started[b]=6;continue;
        }
        if(!left){jungle_game.bridge_age[b]+=32;jungle_game.bridge_started[b]=56;}
        if(!left || left==4 || left==52)claim_blast(12+b,43);
    }
}
/* Bank0 soldier routines 0-2. turns: 129 initializer, 128 start delay, then the number of turns made (at most two). Screen-space
 * collision tests precede the field's scroll, hence `at`. Returns zero when
 * the soldier has no collision this field. */
static uint8_t update_soldier(JungleEnemy *e,uint8_t scroll){
    JungleGame *g=&jungle_game;
    uint16_t at=e->x+scroll;
    if(e->turns==129){
        e->y=(e->y&~15)+4;e->turns=128;
        if(e->x<g->camera+8)e->state=0;
        return 0;
    }
    if(e->turns&128){
        e->x=at;
        if(scroll){
            if(e->attributes&1){if(!(FRAME_COUNTER&1))return 0;}
            else if(!--e->timer)goto enable;
        }
        if(--e->timer)return 0;
enable:
        if(!JungleCollision(at,e->y+16)){e->state=0;return 0;}
        e->turns=0;e->vx=-256;
        if(e->attributes&1){e->x=g->camera+10;e->vx=320;}
        return 1;
    }
    if(e->turns&64){
        /* Sinking: still touches players and shots for sixteen fields. */
        if(e->timer==17)e->y+=16;else if(e->timer==9)e->y+=8;
        e->x=at;if(!--e->timer)e->state=0;
        return e->state;
    }
    if(e->frame&128){
        uint8_t floor=0;
        if(e->vy>=0)floor=JungleCollision(at,e->y+16);
        if(floor==2){e->turns=64;e->timer=17;goto move;}
        if(floor){e->y=(e->y&~15)+4;e->vy=0;e->frame=0;e->vx=e->vx<0?-256:320;}
        else e->vy+=16;
    }else{
        if(++e->frame==48)e->frame=0;
        /* The NES probe wraps within the screen, which turns a soldier back at
         * the right edge. */
        uint8_t floor=JungleCollision(g->camera+(uint8_t)(at-g->camera+(e->vx>>8)),e->y+16);
        if(floor!=1 && floor!=3){
            if((e->attributes&2)&&e->turns<2){e->turns++;e->vx=e->vx<0?320:-256;}
            else{
                /* Two jumps: high and short, or low and long. */
                const JunglePlayer *p=enemy_target(e);
                uint8_t choice=RANDOM_NUM&3;
                uint8_t low=choice==2;
                if(p->y>=e->y+16)low=choice!=1;
                int16_t vx=low?-160:-184;
                e->vy=low?-256:-512;e->vx=e->vx<0?vx:-vx;e->frame=128;
                goto move;
            }
        }
    }
    if(e->turns<2){
        uint16_t x=at+(e->vx<0?-8:8);
        if((uint16_t)(x-g->camera-16)<224 && JungleCollision(x,e->y)==3){
            e->turns++;e->vx=e->vx<0?320:-256;
        }
    }
move:
    e->x=integrate(e->x,&e->xf,e->vx);e->y=integrate(e->y,&e->yf,e->vy);
    if((uint16_t)(e->x-g->camera-8)>=248 || e->y>=232){e->state=0;return 0;}
    return 1;
}
static void new_soldier(uint8_t attributes,uint8_t delay){
    JungleGame *g=&jungle_game;
    /* Enemies are hit in index order, and the NES tests the ones placed in the
     * level before generated ones, so those start further up the list. */
    uint8_t i=3;
    while(g->enemies[i].state){if(++i==GAME_ENEMIES)i=0;if(i==3)return;}
    JungleEnemy *e=&g->enemies[i];
    if(claim_slot(6,i+1)>6)return;
    memset(e,0,sizeof(*e));e->state=1;e->turns=129;e->timer=delay;
    e->x=g->camera+g->gen_x;e->y=g->gen_y;e->attributes=attributes;
}
static uint8_t generator_ground(uint8_t y){
    JungleGame *g=&jungle_game;
    if(JungleCollision(g->camera+g->gen_x,y)!=1)return 0;
    g->gen_y=y-16;g->gen_routine=2;return 1;
}
/* Bank2 $b524: countdown, position search, then spawn rules, one per field.
 * The 6502 carry left in its random sums is kept where it changes a result. */
static void generate_soldiers(uint8_t scroll){
    static const uint8_t rules[13] PROGMEM={
        255,128,128,128,128,128,128,128,64,64,128,255,255};
    static const uint8_t left_side[2] PROGMEM={0x52,0x67}; /* bit set: from left */
    JungleGame *g=&jungle_game;
    uint8_t screen=g->camera>>8,frame=FRAME_COUNTER,random=RANDOM_NUM;
    if(screen!=g->gen_screen){g->gen_screen=screen;g->gen_count=0;}
    if(g->gen_routine<2){
        uint8_t carry=0;
        if(g->gen_routine){
            if((frame&1)&&scroll){if(--g->generation)return;carry=1;}
            else{
                uint8_t before=g->generation;
                g->generation=before-2;if(before>=2)return;
            }
        }
        uint8_t power=strength_now*5;
        g->generation=144-power;if(power)carry=1;
        if(!g->gen_routine){g->gen_routine=1;return;}
        uint16_t sum=(uint16_t)frame+random+carry;
        uint8_t y=(sum&1)?(g->players==2?g->player2.y:0):g->player.y;
        uint8_t mode=frame&3,step=240;
        if(!mode){y=0;step=16;}
        else if(mode==1)y=240;
        g->gen_x=252;
        if(g->gen_count>=30){
            uint8_t k=(frame+random+(sum>>8))&15;
            g->gen_x=(pgm_read_byte(left_side+(k>>3))>>(k&7))&1?10:250;
        }
        uint8_t stop=y;
        do{
            if(generator_ground(y) && y!=stop)return;
            y+=step;
        }while(y!=stop);
        return;
    }
    g->gen_routine=0;
    uint8_t y=g->gen_y,right=g->gen_x>=128,near=0;
    if(y<64||y>=224)return;
    for(uint8_t seat=0;seat<g->players;seat++){
        JunglePlayer *p=seat?&g->player2:&g->player;
        uint8_t x=p->x-g->camera;
        if(p->state!=2 && (right?x>=192:x<64))near=1;
    }
    if(!enemies_attack())return;
    uint16_t x=g->camera+g->gen_x;
    if(JungleCollision(x,y)==3 || JungleCollision(x+(right?-8:8),y)==3 || !free_enemy(0))return;
    uint8_t rule=pgm_read_byte(rules+screen);
    if(rule==255 || ((rule&128)&&(frame&1)) || ((rule&64)&&(frame&3)))return;
    if(near && g->gen_count<30)return;
    uint8_t direction=!right;
    if(scroll && !(random&3)){
        /* A group of three with staggered starts. The turn-back bit counts
         * up from $06, which other NES code leaves behind. */
        uint8_t turn=SCRATCH;
        for(uint8_t delay=32;delay;delay-=16)new_soldier((++turn&2)|direction,delay);
        new_soldier((++turn&2)|direction,1);
        return;
    }
    new_soldier((((uint8_t)(random+frame))&2)|direction,1);
    g->gen_count++;
}
static void update_enemies(uint8_t scroll){
    JungleGame *g=&jungle_game;
    if(g->boss_phase || g->boss_timer)return;
    update_slots();
    for(uint8_t i=0;i<GAME_ENEMIES;i++){
        JungleEnemy *e=&g->enemies[i];if(!e->state)continue;
        if(e->state==3){if(e->x+20<g->camera)e->state=0;continue;}
        if(e->state==2){
            if(e->timer==17)e->vy=-896;
            else{
                e->vy+=48;e->y=integrate(e->y,&e->yf,e->vy);
                e->x=integrate(e->x,&e->xf,e->vx<0?96:-96);
            }
            if(!--e->timer)e->state=0;
            continue;
        }
        uint8_t kind=e->attributes&ENEMY_KIND_MASK;
        /* Supplies and soldiers test the edge after moving. */
        if(kind && kind!=ENEMY_SUPPLY && (e->x>JUNGLE_NES_WIDTH-4 || e->x<g->camera+8)){e->state=0;continue;}
        if(kind==ENEMY_SUPPLY){update_supply(e,scroll);if(e->x<g->camera+8)e->state=0;continue;}
        if(kind==ENEMY_PILL_BOX)update_pill(e,scroll);
        else if(kind==ENEMY_BOSS_GUN)update_boss_gun(e);
        else if(kind==ENEMY_BOSS_DOOR)continue;
        else if(kind==ENEMY_RED_TURRET)update_turret(e,scroll);
        else if((e->attributes&ENEMY_KIND_MASK)==ENEMY_ROTATING_GUN)update_gun(e);
        else if((e->attributes&ENEMY_KIND_MASK)==ENEMY_SNIPER)update_sniper(e,scroll);
        else if(!update_soldier(e,scroll))continue;
        for(uint8_t seat=0;seat<g->players;seat++){
            JunglePlayer *p=seat?&g->player2:&g->player;
            if((p->barrier || !p->invincible) && e->state==1 && enemy_vulnerable(e) && !JungleEnemyIsBackground(e) &&
                player_collision(p,e->x,e->y,seat?g->old_pad2:g->old_pad,0)){
                if(p->barrier){e->state=2;e->timer=17;g->kills++;g->events|=2;} /* B kills on touch */
                else kill_player(p);
            }
        }
    }
    /* Bank2 loads a screen's enemies after every routine has run, so a new
     * enemy's initializer waits for the next field. */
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
    generate_soldiers(scroll);
}
/* Guns and boxes become their burnt-out picture, anything else vanishes. */
static void wreck(JungleEnemy *e){
    uint8_t kind=e->attributes&ENEMY_KIND_MASK;
    if(!JungleEnemyIsBackground(e) || kind==ENEMY_BOSS_DOOR){e->state=0;return;}
    e->state=3;
    e->frame=kind==ENEMY_BOSS_GUN?((e->attributes&1)?40:43):22+(kind==ENEMY_RED_TURRET?(e->attributes&1):0);
}
static void update_bullets(uint8_t scroll){
    JungleGame *g=&jungle_game;
    for(uint8_t i=0;i<GAME_BULLETS;i++){
        JungleBullet *b=&g->bullets[i];if(!b->active)continue;
        /* NES collision sparks retain their weapon slot for six fields. */
        if(b->active==3){if(!--b->vx)b->active=0;continue;}
        /* Laser pieces wait where they were fired; bank6 already allows for
         * the scroll while they do. */
        if((uint8_t)((b->active&127)-6)<10){b->active=(b->active&127)-1;continue;}
        /* A new shot first moves on the next field. Player shots are placed on
         * screen before the scroll, enemy shots after it. */
        if(b->active&64){
            /* Placed this field; its initializer runs on the next one. */
            if(b->active&128)b->active&=127;else{b->active&=63;b->x+=scroll;goto placed;}
            continue;
        }
        if(b->active&128){b->active&=127;if(b->active!=2 && b->active!=4)b->x+=scroll;}
        else{
            uint8_t phase=b->active,last=phase+(phase&32?1:-1);
            if(phase&16){b->x-=swirl(last);b->y-=swirl(last-4);}
            if(phase==4 && b->y>=208){
                /* The blast stays dangerous where the ball came down. */
                if(!--b->vy)b->active=0;
                goto placed;
            }
            b->x=integrate(b->x,&b->xf,b->vx);b->y=integrate(b->y,&b->yf,b->vy);
            if(phase==4){b->vy+=20;if(b->y>=208)b->vy=18;}
            if(phase&16){
                b->x+=swirl(phase);b->y+=swirl(phase-4);
                b->active=(phase&48)|((phase+(phase&32?-1:1))&15);
            }
        }
        placed:;
        uint8_t hostile=b->active==2||b->active==4;
        if(hostile?((uint16_t)(b->x-g->camera-8)>=248 || b->y<0 || b->y>=232):
                (b->x<g->camera+5 || b->x>=g->camera+251 || b->y<5 || b->y>=232)){
            b->active=0;
            continue;
        }
        if(b->active==2||b->active==4){
            for(uint8_t seat=0;seat<g->players && b->active;seat++){
            JunglePlayer *p=seat?&g->player2:&g->player;
            if(p->state||p->invincible)continue;
            if(player_collision(p,b->x,b->y,seat?g->old_pad2:g->old_pad,b->active==4?2:3)){
                b->active=0;kill_player(p);
            }
            }
        }
    }
    /* Each enemy takes at most one shot per field, highest slot first. */
    for(uint8_t j=0;j<GAME_ENEMIES;j++){
        JungleEnemy *e=&g->enemies[j];if(e->state!=1)continue;
        uint8_t kind=e->attributes&ENEMY_KIND_MASK;
        /* A closed pill box still stops shots. */
        if(kind!=ENEMY_PILL_BOX && !enemy_vulnerable(e))continue;
        if(kind==ENEMY_SUPPLY && !(e->turns&128))continue;
        uint8_t ex=e->x-g->camera;
        if((uint16_t)(e->x-g->camera)>=256)continue;
        if(kind==ENEMY_RED_TURRET)ex--; /* its initializer scrolls twice */
        else if(kind>=ENEMY_BOSS_GUN)ex++; /* and these don't scroll at first */
        uint8_t square=kind && kind!=ENEMY_SNIPER && kind!=ENEMY_RED_TURRET;
        for(uint8_t i=GAME_FRIENDLY_BULLETS;i--;){
            JungleBullet *b=&g->bullets[i];
            if(!b->active || b->active==3 || (uint8_t)(b->active-6)<10 || (b->active&128))continue;
            /* Both of bank7's SBCs inherit a clear carry: X from the Y
             * comparison, Y from shifting the outdoor location type. */
            if((uint8_t)(b->x-g->camera-ex+10)>=22)continue;
            if((uint16_t)(b->y-e->y-1+(square?11:18))>=(square?22:36))continue;
            /* Bank7 spends the leading laser piece, whichever one hit. */
            if(b->active==5){b=&g->bullets[i<GAME_PLAYER_SLOTS?0:GAME_PLAYER_SLOTS];while(b->active!=5)b++;}
            b->vx=6;b->active=3;
            if(kind==ENEMY_PILL_BOX && !enemy_vulnerable(e))break;
            if(kind==ENEMY_SUPPLY){e->turns=131;e->attributes&=~ENEMY_EXPOSED;break;}
            if(JungleEnemyIsBackground(e)){
                if(--e->vy>0)break;
                if(kind==ENEMY_PILL_BOX){
                    JungleEnemy *item=free_enemy(0);
                    if(item){
                        /* The item keeps the box's slot; the blast takes a new one. */
                        uint8_t s=slot_of(enemy_id(e));
                        if(s<16)g->slots[s]=enemy_id(item);
                        *item=*e;drop_supply(item);item->turns=3;
                    }
                    claim_blast(item?enemy_id(item):enemy_id(e),43);
                    wreck(e);
                }else if(kind==ENEMY_BOSS_DOOR){
                    /* Guns stay as wrecks, or their background would show them
                     * whole again. Everything else goes. */
                    for(JungleEnemy *o=g->enemies;o<g->enemies+GAME_ENEMIES;o++)if(o->state)wreck(o);
                    memset(g->bullets,0,sizeof(g->bullets));g->gen_screen=0;
                    g->boss_timer=54;g->events|=16; /* 53 fields of explosions */
                }else{
                    wreck(e);
                }
            }else{e->state=2;e->timer=17;}
            g->kills++;g->events|=2;break;
        }
    }
}
/* Bank3 end_level_sequence: after the boss the game holds the controller. It
 * walks right, jumps into the tunnel at screen x 144 and leaves the screen.
 * The soldier generator is finished by now, so its bytes hold the state:
 * gen_screen the step, gen_x and gen_y each player's step, generation the limit. */
static void end_level(uint8_t *pads){
    JungleGame *g=&jungle_game;
    if(!g->gen_screen){
        if(g->boss_timer || (g->player.state && g->player2.state))return;
        g->gen_screen=1;
    }
    g->old_pad=g->old_pad2=pads[0]=pads[1]=0;
    if(g->boss_timer)return;
    if(g->gen_screen==3){g->boss_phase=9;return;}
    uint8_t *step=&g->gen_x,walking=0;
    JunglePlayer *p=&g->player;
    if(g->gen_screen==1){
        if((p->state!=2 && p->jump) || (g->player2.state!=2 && g->player2.jump))return;
        g->gen_x=p->state!=2;g->gen_y=g->player2.state!=2;
        g->gen_screen=2;g->generation=240;g->boss_timer=33;
        return;
    }
    for(uint8_t seat=0;seat<2;seat++,step++,p=&g->player2){
        if(!*step)continue;
        uint8_t x=p->x-g->camera;
        if(*step==2 && p->jump)*step=3;
        else{
            pads[seat]=*step==2?RIGHT|JUMP:RIGHT;
            if(*step==1 && x>=144)*step=2;
        }
        if(x>=248){*step=0;p->x=JUNGLE_NES_WIDTH+64;} /* out of sight */
        walking|=*step;
    }
    if((g->ticks&1) && !--g->generation)walking=0;
    if(!walking){g->gen_screen=3;g->boss_timer=160;}
}
void JungleGameTickPair(uint8_t pad,uint8_t pad2){
    JungleGame *g=&jungle_game;
    g->events=0;
    if(g->boss_phase==8 && !g->paused){
        uint8_t pads[2]={pad,pad2};
        end_level(pads);pad=pads[0];pad2=pads[1];
        if(g->boss_phase==9)return;
    }
    uint8_t pressed=pad&~g->old_pad;g->old_pad=pad;
    uint8_t pressed2=pad2&~g->old_pad2;g->old_pad2=pad2;
    if((g->players==1&&(pressed&SELECT)) || (((pressed|pressed2)&START)&&(g->boss_phase==9 || (g->player.state==2 && (g->players==1||g->player2.state==2))))){
        uint8_t players=g->players;JungleGameStart(players);g->old_pad=pad;g->old_pad2=pad2;return;
    }
    if((pressed|pressed2)&START)g->paused^=1;
    if(g->paused||g->boss_phase==9)return;
    g->ticks++;
    /* The controllers stir the sequence, so every game differs while both
     * Uzenet consoles still agree. */
    uint16_t r=g->rng^((uint16_t)(pressed^pressed2)<<8);
    if(!r)r=0xace1;
    r^=r<<7;r^=r>>9;r^=r<<8;g->rng=r;
    uint16_t before=g->camera;
    update_player(&g->player,pad,pressed);
    if(g->players==2)update_player(&g->player2,pad2,pressed2);
    strength_now=weapon_strength();
    update_camera();update_bridges();update_enemies(g->camera-before);update_bullets(g->camera-before);
    /* The players keep control for 55 fields after the tunnel opens. */
    if(g->boss_timer && !--g->boss_timer && g->boss_phase<8)g->boss_timer=++g->boss_phase<8?8:55;
}
void JungleGameTick(uint8_t pad){JungleGameTickPair(pad,0);}
uint8_t JunglePlayerPose(const JunglePlayer *p,uint8_t pad){
    if(p->state)return 0x0c;
    if(p->water){
        if(!(p->water&4))return p->timer>=11?0x05:0x1e; /* 0x1e: splash, NES sprite 73 */
        if(p->water&8)return p->timer<4?0x05:0x1a;
        if(p->aim>=3 && p->aim<=6)return 0x18; /* ducked: only the ripple */
        if(!p->timer)return 0x19;
        return p->aim==0||p->aim==9?0x1b:p->aim==1||p->aim==8?0x1c:0x1d;
    }
    if(p->edge)return 0x05;
    uint8_t step=p->animation-1;
    if(p->jump)return 0x08+((step/5)&1);
    if(!p->moving){
        if((pad&15)==DOWN)return 0x17;
        if((pad&15)==UP)return 0x16;
        return 0x0f;
    }
    uint8_t frame=(step>>3)%6;
    if(p->aim==1||p->aim==8)return 0x10+frame%3;
    if(p->aim==3||p->aim==6)return 0x13+frame%3;
    if(p->timer)return 0x0d+frame%3;
    static const uint8_t running[6] PROGMEM={2,3,4,5,3,6};
    return pgm_read_byte(running+frame);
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
