/* Fixed-point game simulation, adapted to original NTSC Famicom behavior. */
#ifndef KITTY_GAME_H
#define KITTY_GAME_H
#include <stdint.h>
#define ENEMIES 4
#define CAT_PLAYERS 4
#define PLATFORMS 7
#define FLOOR 200
#ifndef PROGMEM
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define pgm_read_word(p) (*(const uint16_t *)(p))
#endif
typedef struct { int16_t x,y,vx,vy; uint8_t grounded; } Body;
typedef struct { Body body; uint32_t score; uint8_t lives,invulnerable,rise,fall,headDelay,stage,moveClock,accel,skid,death,respawn,extraLife,combo; uint16_t comboTimer; } Cat;
typedef struct { Body body; uint16_t stun; int8_t direction; uint8_t active,kind,hits,angry,clock,hopDelay,turn,grace,hopRise,hopFall; } Enemy;
typedef struct { uint16_t left,right; uint8_t top; } Platform;
typedef struct { Body body; uint8_t active,freeze,target; uint16_t timer; } Ice;
typedef struct { int16_t x,y; int8_t dx,dy; uint8_t active; uint16_t timer; } Hazard;
enum { RAT,DOG,HOPPER,TOKEN };
enum { ACTOR_OFF, ACTOR_WALK, ACTOR_KICKED, ACTOR_SPLASH };
enum { PHASE_PLAYING, PHASE_READY, PHASE_CLEARING };
/* Summed player/enemy half extents from original NTSC actor definitions. */
static const uint8_t contactWidth[4] PROGMEM={10,10,10,7};
static const uint8_t contactHeight[4] PROGMEM={8,9,9,8};
enum { PLAYER_CONTACT_X=19, PLAYER_CONTACT_Y=16 };
enum { FX_JUMP=1,FX_BUMP,FX_FLIP,FX_KICK,FX_COIN,FX_BELL,FX_HURT,FX_CLEAR };
static const Platform platforms[PLATFORMS] PROGMEM={{0,112,56},{144,256,56},{64,192,104},{0,32,112},{224,256,112},{0,96,152},{160,256,152}};
static const int8_t jumpPath[] PROGMEM={-4,-4,-4,-4,-4,-4,-4,-3,-3,-2,-2,-2,-2,-2,-2,-1,-2,-1,-1,-1,0,-1,-1,0,-1,0,0,0};
static const uint8_t fallPath[] PROGMEM={1,0,1,0,1,1,0,1,1,2,1,2,2,2,2,2,2,3,3,3,3};
static const int8_t hopperPath[] PROGMEM={-2,-2,-2,-1,-1,-1,-1,-1,0,-1,0,-1,0};
static const uint8_t hopperFall[] PROGMEM={0,1,0,1,0,1,1,1,2,1,1,2,3,3,4,4};
static const uint16_t recoverTime[3] PROGMEM={504,464,388};
static const uint8_t enemyBasePeriod[3] PROGMEM={3,2,3};
/* (vertical,horizontal) pixel steps: data/actor/motion_strikes.s. */
static const int8_t kickPath[][2] PROGMEM={
    {0,3},{-1,3},{0,3},{0,3},{-1,3},{1,3},{1,3},{0,3},
    {1,3},{2,3},{2,3},{2,2},{2,2},{3,2},{3,2},{3,2},
    {3,1},{3,1},{3,1},{3,1},{4,0},{4,1},{4,0},{4,1},{4,1}};
enum { ENEMY_SPLASH_Y=200, ENEMY_FALL_END=208, SPLASH_FRAMES=15 };
static const uint8_t groupCount[11] PROGMEM={3,5,4,6,4,5,5,5,6,6,5};
static const uint8_t groupDelay[11][6] PROGMEM={
    {5,18,31},{5,18,31,25,31},{5,12,43,12},{3,12,49,6,73,7},
    {12,12,49,12},{12,12,49,6,49},{3,12,49,6,49},
    {3,12,49,6,49},{12,12,49,6,49,18},{3,12,49,6,49,18},{3,12,49,6,6}};
static const uint8_t groupKind[11][6] PROGMEM={
    {RAT,RAT,RAT},{RAT,RAT,RAT,RAT,RAT},{DOG,DOG,DOG,DOG},
    {DOG,DOG,RAT,RAT,DOG,DOG},{HOPPER,HOPPER,HOPPER,HOPPER},
    {HOPPER,HOPPER,DOG,DOG,HOPPER},{RAT,RAT,HOPPER,RAT,RAT},
    {DOG,DOG,HOPPER,DOG,DOG},{HOPPER,DOG,DOG,DOG,HOPPER,DOG},
    {DOG,DOG,DOG,HOPPER,HOPPER,DOG},{RAT,RAT,DOG,RAT,RAT}};
static const uint8_t phaseGroup[] PROGMEM={0,1,255,2,3,4,5,255,6,7,8,9,255,10,7,9,9,255,10,7,9,9,255};
static const uint8_t bonusX[10] PROGMEM={56,200,24,44,212,232,96,160,40,216};
static const uint8_t bonusY[10] PROGMEM={24,24,80,80,80,80,128,128,176,176};
static Cat cats[CAT_PLAYERS];
static Enemy enemies[ENEMIES];
static uint16_t ticks,spawnTimer,bonusTimer,bonusMask;
static uint8_t wave,quota,spawned,defeated,bell,playerCount,flashTimer,flashX,flashTop;
static uint8_t phaseIndex,group,bonus,phaseDone,bumpOwner,soundEvent;
static uint8_t frozenMask,campLevel[CAT_PLAYERS],campTicks[CAT_PLAYERS];
static Ice ice;
static Hazard hazards[2];
/* Cosmetic bursts: two simultaneous collections, three bytes each. */
static struct { uint8_t x,y,time; } sparkles[2];
static void coinBurst(uint8_t x,uint8_t y) {
    uint8_t slot=sparkles[0].time<=sparkles[1].time?0:1;
    sparkles[slot].x=x; sparkles[slot].y=y; sparkles[slot].time=18;
}
static void addScore(Cat *c,uint16_t amount);
/* The reference subtracts byte X coordinates, so contact wraps with the arena. */
static int16_t deltaX(int16_t a,int16_t b) {
    int16_t d=a-b;
    if(d>128*16) d-=256*16;
    if(d< -128*16) d+=256*16;
    return d;
}
static uint8_t touchesEnemy(const Cat *c,const Enemy *e) {
    return abs(deltaX(c->body.x,e->body.x))<pgm_read_byte(&contactWidth[e->kind])*16
        && abs(c->body.y-e->body.y)<pgm_read_byte(&contactHeight[e->kind])*16;
}
static Platform platform(uint8_t i) {
    Platform p={pgm_read_word(&platforms[i].left),pgm_read_word(&platforms[i].right),pgm_read_byte(&platforms[i].top)}; return p;
}
static uint8_t supported(int16_t x,uint8_t top) {
    if(top==FLOOR) return 1;
    for(uint8_t i=0;i<PLATFORMS;i++) {
        if(pgm_read_byte(&platforms[i].top)!=top) continue;
        Platform p=platform(i);
        if(x>=(int16_t)p.left && x<(int16_t)p.right) return 1;
    }
    return 0;
}
static void respawn(uint8_t i) {
    Cat *c=&cats[i]; c->body=(Body){(playerCount>2?88+i*24:(i?136:112))*16,(playerCount>2?32:16)*16,0,0,1};
    c->respawn=255; c->invulnerable=c->death=c->rise=c->fall=c->headDelay=c->stage=c->skid=c->moveClock=c->accel=0;
}
static void placeCats(void) {
    for(uint8_t i=0;i<playerCount;i++) if(cats[i].lives) {
        respawn(i); cats[i].respawn=0; cats[i].body.x=(i<2?(i?224:24):(i==2?80:176))*16;
        cats[i].body.y=(FLOOR-16)*16; cats[i].invulnerable=90;
    }
}
static void nextWave(void) {
    if(wave<99) wave++;
    phaseIndex=wave<=23?wave-1:18+(wave-24)%5;
    group=pgm_read_byte(&phaseGroup[phaseIndex]); bonus=group==255;
    quota=bonus?10:pgm_read_byte(&groupCount[group]); spawned=defeated=phaseDone=0;
    flashTimer=0;
    sparkles[0].time=sparkles[1].time=0;
    frozenMask=0; ice=(Ice){.timer=255};
    hazards[0]=(Hazard){.timer=2480}; hazards[1]=(Hazard){.timer=3100};
    for(uint8_t i=0;i<CAT_PLAYERS;i++) campTicks[i]=0;
    for(uint8_t i=0;i<ENEMIES;i++) enemies[i].active=0;
    if(bonus) { bonusMask=1023; bonusTimer=(wave==3 || wave==8)?1200:900; bell=3; placeCats(); }
    else { bonusMask=0; spawnTimer=pgm_read_byte(&groupDelay[group][0])*11U; }
}
static void newGame(uint8_t count) {
    playerCount=count; wave=0; ticks=0; bell=3;
    spawnTimer=bonusTimer=bonusMask=0;
    bumpOwner=flashX=flashTop=0;
    for(uint8_t i=0;i<CAT_PLAYERS;i++) campLevel[i]=campTicks[i]=0;
    for(uint8_t i=0;i<ENEMIES;i++) enemies[i]=(Enemy){0};
    for(uint8_t i=0;i<CAT_PLAYERS;i++) { cats[i]=(Cat){0}; cats[i].lives=i<count?3:0; }
    nextWave(); placeCats(); soundEvent=FX_CLEAR;
}
static uint8_t stunEnemy(Enemy *e) {
    /* The first sidestepper anger reaction skips actor_bump_score; a flip or
     * re-flip takes the reference's ordinary ten-point bump path. */
    uint8_t score=e->stun || e->kind!=DOG || e->hits;
    if(e->stun) { e->stun=0; e->hits=0; e->angry=1; e->grace=16; }
    else if(e->kind==DOG && !e->hits) { e->hits=1; e->angry=1; }
    else { e->stun=pgm_read_word(&recoverTime[e->kind]); soundEvent=FX_FLIP; }
    e->body.vy=-28; e->body.grounded=0;
    e->hopRise=e->hopFall=0;
    return score;
}
static void bump(uint8_t x,uint8_t top) {
    flashX=x; flashTop=top; flashTimer=12; soundEvent=FX_BUMP;
    for(uint8_t i=0;i<ENEMIES;i++) {
        Enemy *e=&enemies[i];
        if(e->active==ACTOR_WALK && e->kind<TOKEN && e->body.grounded && abs(e->body.x/16+4-x)<24 && e->body.y/16+16==top) {
            e->direction=e->body.x/16+4<x?-1:1;
            if(stunEnemy(e)) addScore(&cats[bumpOwner],10);
        }
    }
    for(uint8_t i=0;i<playerCount;i++) if(i!=bumpOwner && cats[i].lives && !cats[i].death) {
        Body *b=&cats[i].body;
        if(b->grounded && b->y/16+16==top && abs(b->x/16+4-x)<24) { b->grounded=0; cats[i].rise=5; cats[i].fall=0; }
    }
    if(ice.active && ice.body.grounded && ice.body.y/16+16==top && abs(ice.body.x/16+4-x)<24) {
        ice.active=0; ice.timer=255; addScore(&cats[bumpOwner],500);
    }
    for(uint8_t i=0;i<2;i++) if(hazards[i].active && abs(hazards[i].x/16-x)<24 && abs(hazards[i].y/16-top)<12) {
        hazards[i].active=0; hazards[i].timer=620; addScore(&cats[bumpOwner],1000);
    }
}
static void physics(Body *b,uint8_t isCat) {
    int16_t old=b->y;
    b->x+=b->vx;
    if(b->x<0) b->x+=256*16;
    if(b->x>=256*16) b->x-=256*16;
    if(!isCat) { b->vy+=3; if(b->vy>64) b->vy=64; }
    b->y+=b->vy; b->grounded=0;
    int16_t center=(b->x/16+4)%256;
    if(b->vy>=0) {
        for(uint8_t i=0;i<=PLATFORMS;i++) {
            uint8_t top=i==PLATFORMS?FLOOR:pgm_read_byte(&platforms[i].top);
            if(old+256<=top*16 && b->y+256>=top*16 && supported(center,top)) {
                b->y=(top-16)*16; b->vy=0; b->grounded=1; break;
            }
        }
        if(bell && !bonus && center>=120 && center<136 && old+256<=176*16 && b->y+256>=176*16) {
            b->y=160*16; b->vy=0; b->grounded=1;
        }
    } else if(isCat) {
        for(uint8_t i=0;i<PLATFORMS;i++) {
            Platform p=platform(i); uint8_t bottom=p.top+8;
            if(old>=bottom*16 && b->y<bottom*16 && supported(center,p.top)) {
                b->y=bottom*16; b->vy=0; if(isCat==1) bump(center,p.top); break;
            }
        }
        if(bell && !bonus && center>=120 && center<136 && old>=184*16 && b->y<184*16) {
            b->y=184*16; b->vy=0;
            if(isCat==1 && !bonus) { bell--; soundEvent=FX_BELL;
                for(uint8_t i=0;i<ENEMIES;i++) if(enemies[i].active==ACTOR_WALK && enemies[i].kind<TOKEN && enemies[i].body.grounded)
                    if(stunEnemy(&enemies[i])) addScore(&cats[bumpOwner],10);
                if(ice.active && ice.body.grounded) { ice.active=0; ice.timer=255; addScore(&cats[bumpOwner],500); }
                for(uint8_t i=0;i<2;i++) if(hazards[i].active) { hazards[i].active=0; hazards[i].timer=620; addScore(&cats[bumpOwner],1000); }
            }
        }
    }
}
static void addScore(Cat *c,uint16_t amount) {
    c->score=(c->score+amount)%1000000UL;
    if(!c->extraLife && c->score>=20000) { c->extraLife=1; if(c->lives<9) c->lives++; }
}
static void hurtCat(uint8_t i) {
    Cat *c=&cats[i];
    if(c->invulnerable || c->death || c->respawn || !c->lives || bonus) return;
    c->lives--; c->death=60; c->body.vy=-48; c->body.vx=0; c->combo=0; soundEvent=FX_HURT;
}
/* commit=0 moves only a disposable display copy. Geometry still constrains it;
 * no bump, bell, sound, score, enemy or other-player state may change. */
static void moveCatMotion(Cat *c,uint16_t held,uint8_t commit) {
    Body *b=&c->body;
    uint8_t wasGrounded=b->grounded;
    int8_t input=(held&BTN_LEFT)?-1:((held&BTN_RIGHT)?1:0);
    int8_t dir=b->vx<0?-1:1;
    int16_t savedVx=b->vx;
    if(wasGrounded) {
        if(!c->stage && input) { dir=input; c->stage=1; c->accel=8; c->moveClock=0; }
        else if(c->stage && !c->skid && input!=dir) {
            c->skid=c->stage==3?8:5;
            for(uint8_t k=0;k<PLATFORMS;k++) {
                if(!(frozenMask&(1<<k))) continue;
                Platform p=platform(k);
                if(b->y/16+16==p.top && b->x/16+4>=(int16_t)p.left && b->x/16+4<(int16_t)p.right) c->skid=28;
            }
        }
        if(c->skid) { if(--c->skid==0) { c->stage=0; b->vx=0; } }
        else if(c->stage && c->stage<3 && c->accel && --c->accel==0) { c->stage++; c->accel=8; }
        b->vx=c->stage?dir*16:0; savedVx=b->vx;
        if(held&(BTN_A|BTN_B)) { c->rise=1; c->fall=0; c->skid=0; b->grounded=0; if(commit) soundEvent=FX_JUMP; }
    }
    if(c->stage) {
        if(c->moveClock) { c->moveClock--; b->vx=0; }
        else c->moveClock=3-c->stage;
    }
    if(c->headDelay) { c->headDelay--; b->vy=0; }
    else if(c->rise) {
        b->vy=(int8_t)pgm_read_byte(&jumpPath[c->rise-1])*16;
        if(++c->rise>sizeof(jumpPath)) { c->rise=0; c->fall=0; }
    } else if(!wasGrounded) b->vy=(c->fall<sizeof(fallPath)?pgm_read_byte(&fallPath[c->fall++]):4)*16;
    else b->vy=0;
    int16_t intended=b->vy;
    physics(b,commit?1:2); b->vx=savedVx;
    if(intended<0 && !b->vy) { c->rise=0; c->fall=0; c->headDelay=14; }
    if(b->grounded) c->fall=c->rise=c->headDelay=0;
}
static void moveCat(uint8_t i,uint16_t held,uint16_t pressed) {
    (void)pressed; /* NES jumping reads held A; B is our controller alias. */
    Cat *c=&cats[i]; Body *b=&c->body;
    if(c->death) {
        b->vy+=3; b->y+=b->vy;
        if(--c->death==0 && c->lives) respawn(i);
        return;
    }
    if(!c->lives) return;
    if(c->invulnerable) c->invulnerable--;
    if(c->comboTimer && --c->comboTimer==0) c->combo=0;
    if(c->respawn) {
        if(--c->respawn && !(held&(BTN_LEFT|BTN_RIGHT|BTN_A|BTN_B))) return;
        c->respawn=0; b->grounded=0; c->invulnerable=60;
    }
    bumpOwner=i; moveCatMotion(c,held,1);
}
static void collideCatPair(uint8_t one,uint8_t two) {
    Cat *a=&cats[one],*b=&cats[two];
    if(playerCount<2 || !a->lives || !b->lives || a->death || b->death || a->respawn || b->respawn) return;
    int16_t dx=deltaX(b->body.x,a->body.x),dy=b->body.y-a->body.y;
    if(abs(dx)>=PLAYER_CONTACT_X*16 || abs(dy)>=PLAYER_CONTACT_Y*16) return;
    if(abs(dy)>=10*16) {
        Cat *upper=dy>0?a:b,*lower=dy>0?b:a;
        upper->body.y=lower->body.y-16*16;
        upper->rise=12; upper->fall=0; upper->body.grounded=0;
        lower->rise=0; lower->headDelay=14;
    } else {
        int16_t speed=a->body.vx; a->body.vx=b->body.vx; b->body.vx=speed;
        a->skid=b->skid=8;
        int16_t middle=a->body.x+dx/2;
        a->body.x=(middle+(dx>=0?-9:9)*16+256*16)%(256*16);
        b->body.x=(middle+(dx>=0?10:-10)*16+256*16)%(256*16);
    }
}
static void collideCats(void) {
    for(uint8_t i=0;i<playerCount;i++) for(uint8_t j=i+1;j<playerCount;j++) collideCatPair(i,j);
}
/* Kicked enemies ignore platforms and contact. Reuse hopper path/timer fields
 * while in these mutually exclusive states, without enlarging Enemy. */
static void updateKicked(Enemy *e) {
    if(e->active==ACTOR_SPLASH) {
        if(e->hopDelay && --e->hopDelay) return;
        if(phaseDone==PHASE_CLEARING) { e->active=ACTOR_OFF; return; }
        uint8_t right=e->body.x>=128*16;
        *e=(Enemy){.body={(right?240:16)*16,40*16,0,0,1},.direction=right?-1:1,.active=ACTOR_WALK,.kind=TOKEN,.grace=24};
        return;
    }
    int8_t dy=4,dx=0;
    if(e->hopRise<sizeof(kickPath)/sizeof(kickPath[0])) {
        dy=(int8_t)pgm_read_byte(&kickPath[e->hopRise][0]);
        dx=(int8_t)pgm_read_byte(&kickPath[e->hopRise][1]);
        e->hopRise++;
    }
    e->body.y+=dy*16;
    if(e->body.y>=ENEMY_FALL_END*16) {
        e->active=ACTOR_SPLASH; e->hopDelay=SPLASH_FRAMES;
        e->body.y=ENEMY_SPLASH_Y*16; e->body.vx=e->body.vy=0;
        return;
    }
    e->body.x=(e->body.x+e->direction*dx*16+256*16)%(256*16);
    e->body.vx=e->direction*dx*16; e->body.vy=dy*16;
}
static void kick(Cat *c,Enemy *e) {
    if(e->active!=ACTOR_WALK || e->kind==TOKEN) return;
    if(c->combo<4) c->combo++;
    addScore(c,800U*c->combo); c->comboTimer=52;
    e->active=ACTOR_KICKED; e->stun=0; e->hits=e->angry=0;
    e->direction=c->body.vx? (c->body.vx<0?1:-1):(deltaX(e->body.x,c->body.x)<0?-1:1);
    e->body.grounded=0; e->hopRise=e->hopFall=e->hopDelay=e->turn=e->clock=0;
    defeated++; soundEvent=FX_KICK;
    updateKicked(e);
}
static void updateEnemies(void) {
    if(spawnTimer) spawnTimer--;
    if(!spawnTimer && spawned<quota) for(uint8_t i=0;i<ENEMIES;i++) if(!enemies[i].active) {
        uint8_t side=spawned&1;
        enemies[i]=(Enemy){.body={(side?240:16)*16,40*16,0,0,1},.direction=side?-1:1,.active=1,.kind=pgm_read_byte(&groupKind[group][spawned]),.grace=24};
        spawned++; if(spawned<quota) spawnTimer=pgm_read_byte(&groupDelay[group][spawned])*11U;
        break;
    }
    for(uint8_t i=0;i<ENEMIES;i++) if(enemies[i].active) {
        Enemy *e=&enemies[i];
        if(e->active>=ACTOR_KICKED) { updateKicked(e); continue; }
        if(phaseDone==PHASE_CLEARING) { e->active=ACTOR_OFF; continue; }
        if(e->grace) e->grace--;
        if(e->stun && e->body.grounded && --e->stun==0) { e->hits=0; if(e->angry<2) e->angry++; e->grace=16; }
        uint8_t period=e->kind==TOKEN?2:pgm_read_byte(&enemyBasePeriod[e->kind]);
        period=period>e->angry?period-e->angry:1;
        /* NTSC last-enemy selection forces the top shellcreeper/sidestepper
         * tier; fighterfly is excluded in src/obj/actor/proc.s. */
        if(quota-defeated==1 && e->kind<=DOG) period=1;
        if(e->turn) { e->turn--; e->body.vx=0; }
        else if(e->clock) { e->clock--; e->body.vx=0; }
        else { e->clock=period-1; e->body.vx=e->stun?0:e->direction*16; }
        if(e->kind==HOPPER && !e->stun && !e->grace) {
            if(e->body.grounded) {
                if(e->hopDelay) e->hopDelay--;
                else { e->hopRise=e->body.y==(FLOOR-16)*16?4:1; e->hopFall=0; }
            }
            if(e->hopRise) {
                e->body.vy=(int8_t)pgm_read_byte(&hopperPath[e->hopRise-1])*16-3;
                if(++e->hopRise>sizeof(hopperPath)) e->hopRise=0;
            } else if(!e->body.grounded) {
                e->body.vy=(e->hopFall<sizeof(hopperFall)?pgm_read_byte(&hopperFall[e->hopFall++]):4)*16-3;
            }
        }
        uint8_t wasGrounded=e->body.grounded;
        physics(&e->body,0);
        if(e->kind==HOPPER && !wasGrounded && e->body.grounded) { e->hopDelay=8; e->hopRise=e->hopFall=0; }
        if(!e->stun && e->body.grounded && e->body.y==(FLOOR-16)*16 && (e->body.x<8*16 || e->body.x>248*16)) {
            if(e->kind==TOKEN) { e->active=0; continue; }
            e->body.y=40*16; e->body.x=(e->direction>0?16:240)*16; e->body.vy=0; e->grace=24;
        }
        for(uint8_t j=0;j<playerCount;j++) if(cats[j].lives && !cats[j].death && !cats[j].respawn) {
            Cat *c=&cats[j];
            if(touchesEnemy(c,e)) {
                if(e->kind==TOKEN) { coinBurst(e->body.x/16,e->body.y/16+4); e->active=0; addScore(c,800); soundEvent=FX_COIN; break; }
                if(e->stun) { kick(c,e); break; }
                if(!e->grace) hurtCat(j);
            }
        }
    }
    for(uint8_t i=0;i<ENEMIES;i++) for(uint8_t j=i+1;j<ENEMIES;j++) {
        Enemy *a=&enemies[i],*b=&enemies[j];
        if(a->active==ACTOR_WALK && b->active==ACTOR_WALK && a->kind<TOKEN && b->kind<TOKEN && !a->stun && !b->stun && !a->turn && !b->turn && abs(deltaX(a->body.x,b->body.x))<8*16 && abs(a->body.y-b->body.y)<8*16) {
            /* Resolve penetration before the turn pause. Otherwise both actors
             * can still overlap when the pause expires and reverse forever. */
            int16_t dx=deltaX(b->body.x,a->body.x);
            int16_t middle=a->body.x+dx/2;
            a->direction=dx>=0?-1:1; b->direction=-a->direction;
            a->body.x=(middle+a->direction*4*16+256*16)%(256*16);
            b->body.x=(middle+b->direction*4*16+256*16)%(256*16);
            a->turn=b->turn=24;
        }
    }
    if(defeated==quota && phaseDone==PHASE_PLAYING) {
        phaseDone=PHASE_CLEARING; soundEvent=FX_CLEAR;
        ice.active=hazards[0].active=hazards[1].active=0;
        for(uint8_t i=0;i<ENEMIES;i++) if(enemies[i].active==ACTOR_WALK) enemies[i].active=ACTOR_OFF;
    }
    if(phaseDone==PHASE_CLEARING) {
        uint8_t pending=0;
        for(uint8_t i=0;i<ENEMIES;i++) pending|=enemies[i].active;
        if(!pending) phaseDone=PHASE_READY;
    }
}
static void updateBonus(void) {
    if(bonusTimer) bonusTimer--;
    for(uint8_t k=0;k<10;k++) if(bonusMask&(1<<k)) {
        for(uint8_t i=0;i<playerCount;i++) if(cats[i].lives && !cats[i].death) {
            if(abs(cats[i].body.x/16+4-pgm_read_byte(&bonusX[k]))<10 && abs(cats[i].body.y/16+8-pgm_read_byte(&bonusY[k]))<14) {
                coinBurst(pgm_read_byte(&bonusX[k])-4,pgm_read_byte(&bonusY[k]));
                bonusMask&=~(1<<k); defeated++; addScore(&cats[i],800); soundEvent=FX_COIN; break;
            }
        }
    }
    if(!bonusTimer || !bonusMask) {
        if(!bonusMask) for(uint8_t i=0;i<playerCount;i++) if(cats[i].lives) addScore(&cats[i],wave==3?3000:5000);
        phaseDone=1; soundEvent=FX_CLEAR;
    }
}
/* Hazard paths are an Uzebox adaptation; their exact NES animation state
 * machines remain a separate fidelity check (see README). */
static void updateEnvironment(void) {
    if(wave>=9 && frozenMask!=((1<<2)|(1<<5)|(1<<6))) {
        if(!ice.active) {
            if(ice.timer) ice.timer--;
            else { ice.active=1; ice.freeze=0; ice.body=(Body){(ticks&1?16:240)*16,40*16,ticks&1?16:-16,0,1}; }
        } else if(ice.freeze) {
            if(--ice.freeze==0) { frozenMask|=1<<ice.target; ice.active=0; ice.timer=255; }
        } else {
            physics(&ice.body,0);
            for(uint8_t i=0;i<3;i++) {
                uint8_t k=i==0?2:(i==1?5:6); Platform p=platform(k);
                if(!(frozenMask&(1<<k)) && ice.body.grounded && ice.body.y/16+16==p.top && abs(ice.body.x/16-(int)((p.left+p.right)/2))<2) {
                    ice.freeze=128; ice.target=k; break;
                }
            }
            if(ice.body.grounded && ice.body.y==(FLOOR-16)*16 && (ice.body.x<8*16 || ice.body.x>248*16)) { ice.body.y=40*16; ice.body.vy=0; }
        }
        if(ice.active) for(uint8_t i=0;i<playerCount;i++) if(abs(cats[i].body.x-ice.body.x)<7*16 && abs(cats[i].body.y-ice.body.y)<14*16) hurtCat(i);
    }
    for(uint8_t i=0;i<playerCount;i++) if(cats[i].lives && !cats[i].death && !cats[i].respawn) {
        uint8_t level=cats[i].body.y/16+16<=56?3:(cats[i].body.y/16+16<=112?2:(cats[i].body.y/16+16<=152?1:0));
        if(level!=campLevel[i]) { campLevel[i]=level; campTicks[i]=0; }
        else if(campTicks[i]<241) campTicks[i]++;
        if(campTicks[i]==241 && !hazards[0].active && !hazards[0].timer) {
            hazards[0]=(Hazard){.x=cats[i].body.x<128*16?232*16:24*16,.y=(level==0?188:(level==1?140:(level==2?92:44)))*16,.dx=cats[i].body.x<128*16?-1:1,.active=1,.timer=600};
            campTicks[i]=0;
        }
    }
    for(uint8_t i=0;i<2;i++) {
        Hazard *h=&hazards[i];
        if(!h->active) {
            if(h->timer) h->timer--;
            else if(i==1) *h=(Hazard){.x=80*16,.y=24*16,.dx=1,.dy=1,.active=1,.timer=1200};
            continue;
        }
        if(!h->timer || --h->timer==0) { h->active=0; h->timer=620; continue; }
        h->x+=h->dx*16;
        if(i) {
            h->y+=h->dy*8;
            if(h->y<16*16 || h->y>188*16 || supported(h->x/16,h->y/16)) h->dy=-h->dy;
            if(h->x<8*16 || h->x>248*16) h->dx=-h->dx;
        } else if(h->x<0 || h->x>=256*16) { h->active=0; h->timer=620; }
        for(uint8_t j=0;j<playerCount;j++) if(abs(cats[j].body.x+4*16-h->x)<7*16 && abs(cats[j].body.y+8*16-h->y)<12*16) hurtCat(j);
    }
}
static void updateGame(const uint16_t held[CAT_PLAYERS],const uint16_t pressed[CAT_PLAYERS]) {
    ticks++; soundEvent=0;
    for(uint8_t i=0;i<2;i++) if(sparkles[i].time) sparkles[i].time--;
    if(flashTimer) flashTimer--;
    for(uint8_t i=0;i<playerCount;i++) if(phaseDone!=PHASE_CLEARING || cats[i].death) moveCat(i,held[i],pressed[i]);
    if(phaseDone!=PHASE_CLEARING) collideCats();
    if(bonus) updateBonus(); else { updateEnemies(); if(!phaseDone) updateEnvironment(); }
}
#endif
