#include "../fifo_display/game.h"
#include "../fifo_display/motion_profiles.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#undef assert
#define assert(test) do {if(!(test)){fprintf(stderr,"FAIL line %d: %s; hp=%u/%u state=%u/%u age=%u/%u stop=%u\n",__LINE__,#test,game.fighter[0].hp,game.fighter[1].hp,game.fighter[0].state,game.fighter[1].state,game.fighter[0].age,game.fighter[1].age,game.hitstop);abort();}}while(0)
/* Existing timing assertions count simulation ticks, excluding hitstop.
 * Tests below call GameStep directly when checking real video-tick pauses. */
static uint16_t shortcuts(uint16_t x){return x|((x&(G_Y|G_X))?G_CPU_COMMAND:0);}
static void Step(uint16_t a,uint16_t b){
    a=shortcuts(a);b=shortcuts(b);
    while(game.hitstop)GameStep(game.previous[0],game.previous[1]);
    GameStep(a,b);
}
static void ticks(unsigned n,unsigned a,unsigned b){while(n--)Step(a,b);}
static void close_range(void){GameReset();game.fighter[0].x=336;game.fighter[1].x=368;}
int main(void){
    GameReset();ticks(8,G_RIGHT,0);assert(game.fighter[0].x==80);
    ticks(100,G_RIGHT,0);assert(game.fighter[1].x-game.fighter[0].x==20);
    GameReset();ticks(25,G_B,0);assert(game.fighter[1].hp==G_MAX_HP); /* whiff */
    close_range();ticks(24,G_B,0);assert(game.fighter[1].hp==139);
    ticks(60,G_B,0);assert(game.fighter[1].hp==139); /* edge, no repeat */
    close_range();ticks(7,G_B,G_RIGHT);assert(game.fighter[1].hp==G_MAX_HP);
    assert(game.fighter[1].state==G_BLOCK); /* held-away wall block */
    close_range();ticks(7,G_B,G_LEFT);assert(game.fighter[1].hp==139);
    assert(game.fighter[1].state==G_HIT); /* wrong direction cannot block */
    close_range();ticks(33,G_A,0);assert(game.fighter[1].hp==139);
    close_range();ticks(7,G_B,G_B);assert(game.fighter[0].hp==139&&game.fighter[1].hp==139);
    GameReset();Step(G_UP,0);unsigned peak=0;
    for(unsigned i=0;i<53;i++){Step(G_RIGHT,0);if(game.fighter[0].lift>peak)peak=game.fighter[0].lift;}
    assert(peak==46&&game.fighter[0].lift==0&&game.fighter[0].state==G_IDLE);
    GameReset();game.fighter[0].x=48;game.fighter[1].x=54;
    game.fighter[0].state=G_JUMP;game.fighter[0].age=53;game.fighter[0].lift=1;
    Step(0,0);assert(game.fighter[1].x-game.fighter[0].x==20);
    Step(G_LEFT,G_RIGHT);assert(game.fighter[1].x-game.fighter[0].x==24);
    close_range();Step(G_UP,0);ticks(43,0,0);Step(G_A,0);ticks(4,0,0);assert(game.fighter[1].hp==134);
    close_range();game.fighter[1].hp=1;ticks(4,G_B,0);
    assert(game.fighter[1].state==G_KO&&game.fighter[0].wins==1&&game.round_delay==120);
    for(unsigned n=0;n<449;n++)GameStep(0,0);
    assert(game.fighter[1].hp==0);
    GameStep(0,0);assert(game.fighter[1].hp==G_MAX_HP&&game.fighter[0].wins==1);
    game.fighter[0].x=336;game.fighter[1].x=368;game.fighter[1].hp=1;ticks(4,G_B,0);
    assert(game.match_over==1);ticks(480,0,0);assert(game.fighter[1].hp==0);
    Step(G_START,0);assert(!game.match_over&&game.fighter[0].wins==0&&game.fighter[1].hp==G_MAX_HP);
    close_range();game.fighter[0].hp=game.fighter[1].hp=1;ticks(7,G_B,G_B);
    assert(!game.match_over&&!game.fighter[0].wins&&!game.fighter[1].wins);
    GameReset();for(unsigned i=0;i<6000&&!game.match_over;i++)GameTick(0);
    assert(game.match_over==2); /* CPU approaches, attacks and wins two rounds */
    GameReset();game.tick=65534;ticks(4,0,0);assert(game.tick==2);
    /* Relative motions, expiration, facing changes, and debug shortcuts. */
    GameReset();Step(G_DOWN,0);Step(G_DOWN|G_RIGHT,0);Step(G_RIGHT|G_B,0);
    assert(game.fighter[0].state==G_FIREBALL);
    ticks(12,0,0);assert(game.projectile[0].active);
    GameReset();game.fighter[0].x=160;game.fighter[1].x=64;
    Step(G_DOWN,0);Step(G_DOWN|G_LEFT,0);Step(G_LEFT|G_B,0);
    assert(game.fighter[0].state==G_FIREBALL&&game.fighter[0].face==1);
    GameReset();Step(G_RIGHT,0);Step(G_DOWN,0);Step(G_DOWN|G_RIGHT|G_B,0);
    assert(game.fighter[0].state==G_UPPERCUT);
    GameReset();game.fighter[0].x=160;game.fighter[1].x=64;
    Step(G_LEFT,0);Step(G_DOWN,0);Step(G_DOWN|G_LEFT|G_B,0);
    assert(game.fighter[0].state==G_UPPERCUT);
    GameReset();Step(G_DOWN,0);ticks(19,G_DOWN,0);Step(G_DOWN|G_RIGHT,0);Step(G_RIGHT|G_B,0);
    assert(game.fighter[0].state==G_FIREBALL); /* original parser rearms after timeout while Down is held */
    GameReset();Step(G_DOWN,0);ticks(19,0,0);Step(G_DOWN|G_RIGHT,0);Step(G_RIGHT|G_B,0);
    assert(game.fighter[0].state==G_PUNCH); /* expired motion without a new first direction */
    GameReset();Step(G_DOWN,0);Step(G_DOWN|G_RIGHT,0);
    game.fighter[0].x=180;Step(G_LEFT|G_B,0);assert(game.fighter[0].state==G_FIREBALL); /* relative direction history survives a side change */
    GameReset();ticks(13,G_Y,0);assert(game.projectile[0].active);
    ticks(40,G_Y,0);assert(game.fighter[0].state==G_IDLE); /* held Y doesn't recast */
    GameReset();game.projectile[0]=(Projectile){300,1,0,90};Step(G_Y,0);
    assert(game.fighter[0].state==G_IDLE&&game.projectile[0].active); /* one per owner */
    close_range();ticks(13,G_Y,0);assert(game.fighter[1].hp==129&&!game.projectile[0].active);
    close_range();ticks(13,G_Y,G_RIGHT);assert(game.fighter[1].hp==142); /* chip */
    close_range();ticks(7,G_Y,G_B);assert(game.fighter[0].state==G_HIT);
    ticks(20,0,0);assert(!game.projectile[0].active); /* interrupted before spawn */
    close_range();ticks(18,G_X,0);assert(game.fighter[1].hp==128);
    ticks(40,G_X,0);assert(game.fighter[0].lift==0&&game.fighter[0].state==G_IDLE);
    close_range();ticks(2,0,G_B);Step(G_X,G_B);Step(0,0);
    assert(game.fighter[0].hp==G_MAX_HP); /* uppercut startup invulnerability */
    close_range();game.fighter[0].state=G_UPPERCUT;game.fighter[0].age=20;
    game.fighter[1].state=G_PUNCH;game.fighter[1].age=6;
    Step(0,0);assert(game.fighter[0].hp==139); /* punishable recovery */
    GameReset();game.projectile[0]=(Projectile){110,1,0,90};game.projectile[1]=(Projectile){130,1,1,90};
    Step(0,0);assert(!game.projectile[0].active&&!game.projectile[1].active);
    /* Opposite releases at minimum spacing cross before an endpoint overlap.
     * Both facing orders must clash, without either shot hitting a fighter. */
    for(unsigned face=0;face<2;face++){
        GameReset();
        for(unsigned i=0;i<2;i++){
            Fighter *f=&game.fighter[i];f->x=100+20*(i^face);f->face=i^face;f->state=G_FIREBALL;
            unsigned style=FighterStyle(i),age=1;
            while(!(MotionFrameAt(style,0,age).flags&2)){age++;assert(age<100);}
            f->age=age-1;
        }
        Step(0,0);assert(!game.projectile[0].active&&!game.projectile[1].active);
        assert(game.fighter[0].hp==G_MAX_HP&&game.fighter[1].hp==G_MAX_HP);
    }
    GameReset();game.projectile[0]=(Projectile){173,1,0,90};game.projectile[1]=(Projectile){83,1,1,90};
    Step(0,0);assert(game.fighter[0].hp==134&&game.fighter[1].hp==133); /* projectile trade */
    close_range();game.fighter[1].state=G_JUMP;game.fighter[1].age=17;
    game.projectile[0]=(Projectile){380,1,0,90};Step(0,0);
    assert(game.fighter[1].hp==G_MAX_HP&&game.projectile[0].active); /* jump clears shot */
    GameReset();game.projectile[0]=(Projectile){20,1,0,1};Step(0,0);assert(!game.projectile[0].active);
    close_range();game.fighter[1].hp=12;ticks(13,G_Y,0);
    assert(game.round_delay&&!game.projectile[0].active&&!game.projectile[1].active);
    /* Crouch movement, mid/low/overhead guard rules, both facings. */
    close_range();ticks(8,G_DOWN|G_RIGHT,0);
    assert(game.fighter[0].x==336&&game.fighter[0].state==G_CROUCH);
    assert(GamePose(0)==69);Step(0,0);assert(game.fighter[0].state==G_IDLE);
    close_range();ticks(21,G_DOWN|G_B,0);assert(game.fighter[1].hp==139);
    ticks(40,G_DOWN|G_B,0);assert(game.fighter[1].hp==139);
    close_range();ticks(9,G_DOWN|G_A,G_RIGHT);assert(game.fighter[1].hp==139);
    close_range();ticks(9,G_DOWN|G_A,G_DOWN|G_RIGHT);
    assert(game.fighter[1].hp==G_MAX_HP&&game.fighter[1].state==G_CROUCH_BLOCK);
    close_range();ticks(9,G_DOWN|G_A,G_DOWN|G_LEFT);assert(game.fighter[1].hp==139);
    close_range();ticks(7,G_B,G_DOWN|G_RIGHT);assert(game.fighter[1].hp==G_MAX_HP);
    close_range();ticks(6,G_DOWN|G_B,G_RIGHT);assert(game.fighter[1].hp==G_MAX_HP);
    close_range();ticks(6,G_DOWN|G_B,G_DOWN|G_RIGHT);assert(game.fighter[1].hp==G_MAX_HP);
    close_range();Step(G_UP,G_DOWN|G_RIGHT);ticks(35,0,G_DOWN|G_RIGHT);Step(G_R,G_DOWN|G_RIGHT);ticks(12,0,G_DOWN|G_RIGHT);
    assert(game.fighter[1].hp==130); /* overhead beats crouch guard */
    close_range();Step(G_UP,G_RIGHT);ticks(43,0,G_RIGHT);Step(G_A,G_RIGHT);ticks(4,0,G_RIGHT);assert(game.fighter[1].hp==G_MAX_HP);
    close_range();game.fighter[0].x=0;game.fighter[1].x=32;
    ticks(9,G_LEFT,G_DOWN|G_A);assert(game.fighter[0].hp==139);
    close_range();game.fighter[0].x=0;game.fighter[1].x=32;
    ticks(9,G_DOWN|G_LEFT,G_DOWN|G_A);assert(game.fighter[0].hp==G_MAX_HP);
    close_range();ticks(13,G_Y,G_DOWN|G_RIGHT);assert(game.fighter[1].hp==142);
    close_range();game.fighter[1].hp=1;ticks(6,G_DOWN|G_B,0);
    assert(game.fighter[1].state==G_KO&&GamePose(1)==64+G_RYU_POSES+ReactionFrameAt(1,game.reaction[1].script,game.fighter[1].age).pose);
    /* Contact cancels, strict window boundaries, and motions during startup. */
    close_range();ticks(7,G_B,0);Step(G_Y,0);
    assert(game.fighter[0].state==G_FIREBALL);
    ticks(12,0,0);assert(game.fighter[1].hp==124); /* punch into fireball combo */
    close_range();game.fighter[0].x=348;ticks(7,G_B,0);Step(G_X,0);ticks(4,0,0);
    assert(game.fighter[1].hp==123); /* punch into uppercut combo */
    close_range();ticks(3,G_B,0);Step(G_X,0);
    assert(game.fighter[0].state==G_UPPERCUT); /* original early/whiff cancel */
    close_range();ticks(7,G_B,G_RIGHT);Step(G_X,G_RIGHT);
    assert(game.fighter[0].state==G_UPPERCUT); /* blocked punch cancels */
    GameReset();ticks(7,G_B,0);Step(G_Y,0);
    assert(game.fighter[0].state==G_FIREBALL); /* original window permits whiffs */
    close_range();ticks(12,G_B,0);Step(G_X,0);
    assert(game.fighter[0].state==G_IDLE); /* terminal entry cannot cancel */
    close_range();ticks(8,G_B,0);Step(G_X,0);
    assert(game.fighter[0].state==G_UPPERCUT); /* last eligible age */
    close_range();ticks(9,G_B,0);Step(G_X,0);
    assert(game.fighter[0].state==G_PUNCH); /* expired countdown */
    close_range();ticks(7,G_A,0);Step(G_Y,0);
    assert(game.fighter[0].state==G_FIREBALL); /* kicks use the same countdown */
    close_range();ticks(11,G_A,0);Step(G_Y,0);
    assert(game.fighter[0].state==G_KICK); /* kick countdown expired */
    close_range();ticks(6,G_DOWN|G_B,0);Step(G_Y,0);
    assert(game.fighter[0].state==G_FIREBALL);
    close_range();ticks(12,G_DOWN|G_B,0);Step(G_X,0);
    assert(game.fighter[0].state==G_CROUCH); /* expired cancel; original normal has ended */
    close_range();Step(G_B,0);Step(G_DOWN,0);
    Step(G_DOWN|G_RIGHT,0);GameStep(G_RIGHT,0);GameStep(G_RIGHT|G_B,0);
    while(game.hitstop){GameStep(G_RIGHT|G_B,0);}GameStep(G_RIGHT|G_B,0);
    assert(game.fighter[0].state==G_FIREBALL); /* motion spans startup/contact */
    close_range();game.fighter[0].x=0;game.fighter[1].x=32;
    Step(0,G_B);Step(0,G_DOWN);Step(0,G_DOWN|G_LEFT);
    GameStep(0,G_LEFT);GameStep(0,G_LEFT|G_B);
    while(game.hitstop){GameStep(0,G_LEFT|G_B);}GameStep(0,G_LEFT|G_B);
    assert(game.fighter[1].state==G_FIREBALL); /* mirrored cancel */
    close_range();ticks(7,G_B,0);game.projectile[0]=(Projectile){0,1,1,90};
    Step(G_Y,0);assert(game.fighter[0].state==G_PUNCH);
    Step(G_X,0);assert(game.fighter[0].state==G_UPPERCUT);
    close_range();ticks(7,G_B,0);Step(G_UP,0);
    assert(game.fighter[0].state==G_PUNCH); /* contact doesn't allow jump cancel */
    /* Video-tick impact pause, buffered cancels, and committed jump drift. */
    GameReset();GameStep(G_UP|G_RIGHT,0);ticks(52,G_LEFT,0);
    assert(game.fighter[0].x==136&&game.fighter[0].state==G_IDLE);
    GameReset();GameStep(G_UP,0);ticks(53,G_RIGHT,0);
    assert(game.fighter[0].x==64); /* no steering a neutral jump */
    GameReset();game.fighter[0].x=160;game.fighter[1].x=64;
    GameStep(G_UP|G_LEFT,0);ticks(52,G_RIGHT,0);assert(game.fighter[0].x==88);
    close_range();game.fighter[1].state=G_JUMP;game.fighter[1].age=17;
    game.fighter[1].lift=16;game.fighter[0].state=G_CROUCH_KICK;game.fighter[0].age=8;
    GameStep(0,0);assert(game.fighter[1].hp==G_MAX_HP); /* low kick misses tucked feet */
    close_range();game.projectile[0]=(Projectile){10,1,0,90};ticks(4,G_B,0);
    assert(game.hitstop==10&&game.fighter[0].x==332); /* corner recoil */
    Fighter frozen[2];Projectile shots[2];
    memcpy(frozen,game.fighter,sizeof(frozen));memcpy(shots,game.projectile,sizeof(shots));
    uint16_t frozen_tick=game.tick;
    for(unsigned i=0;i<10;i++){
        GameStep(0,0);
        assert(!memcmp(frozen,game.fighter,sizeof(frozen)));
        assert(!memcmp(shots,game.projectile,sizeof(shots))&&game.tick==frozen_tick);
        assert(game.hitstop==9-i);
    }
    GameStep(0,0);assert(game.tick==frozen_tick+1&&game.fighter[0].age==5);
    close_range();ticks(4,G_B,G_RIGHT);assert(game.hitstop==10);
    for(unsigned i=0;i<10;i++)GameStep(0,G_RIGHT);
    assert(!game.hitstop&&game.fighter[1].hp==G_MAX_HP);
    close_range();ticks(4,G_B,0);
    GameStep(G_DOWN,0);GameStep(G_DOWN|G_RIGHT,0);GameStep(G_RIGHT|G_B,0);
    assert(game.pending_special[0]==G_FIREBALL&&game.fighter[0].state==G_PUNCH);
    while(game.hitstop)GameStep(0,0);
    GameStep(0,0);
    assert(game.fighter[0].state==G_FIREBALL&&!game.pending_special[0]);
    ticks(12,0,0);assert(game.fighter[1].hp==125); /* released input survived pause */
    close_range();ticks(7,G_B,0);GameStep(G_START,0);
    assert(!game.hitstop&&!game.pending_special[0]&&game.fighter[0].hp==G_MAX_HP);
    GameReset();ticks(20,G_B,0);assert(!game.hitstop); /* whiff has no pause */
    close_range();ticks(4,G_B,G_B);assert(game.hitstop==10); /* trades don't double it */
    close_range();ticks(13,G_Y,0);assert(game.fighter[0].x==336); /* no shot recoil */
    close_range();game.fighter[0].x=0;game.fighter[1].x=32;ticks(7,0,G_B);
    assert(game.fighter[1].x==36); /* mirrored corner recoil */
    close_range();ticks(7,G_B,0);assert(GamePose(0)==66);
    close_range();ticks(7,0,G_B);assert(GamePose(1)==64+G_RYU_POSES+2);
    close_range();ticks(11,G_A,0);assert(GamePose(0)==75);
    close_range();ticks(6,G_DOWN|G_B,0);assert(GamePose(0)==83);
    close_range();ticks(9,0,G_DOWN|G_A);assert(GamePose(1)==64+G_RYU_POSES+36);
    /* Knockdown lifecycle: launch, protected fall, floor time and wake-up. */
    close_range();game.fighter[0].x=344;ticks(4,G_X,0);
    assert(game.fighter[1].hp==125&&game.fighter[1].state==G_FALL);
    assert(GamePose(1)==64+G_RYU_POSES+ReactionFrameAt(1,9,0).pose);
    unsigned fall_ticks=0;
    while(game.fighter[1].state==G_FALL&&fall_ticks++<80)Step(0,0);
    assert(fall_ticks==50&&game.fighter[1].state==G_DOWNED&&game.fighter[1].lift==0);
    assert(game.fighter[1].age==4);
    ticks(4,0,0);assert(game.fighter[1].state==G_FALL&&game.reaction[1].phase==1);
    ticks(19,0,0);assert(game.fighter[1].state==G_DOWNED&&game.fighter[1].age==8);
    ticks(8,0,0);assert(game.fighter[1].state==G_RISE&&game.fighter[1].age==29);
    assert(GamePose(1)==64+G_RYU_POSES+ReactionFrameAt(1,8,1).pose);
    ticks(28,0,0);assert(game.fighter[1].state==G_RISE);
    Step(0,0);assert(game.fighter[1].state==G_RISE&&!game.fighter[1].age);
    Step(0,0);assert(game.fighter[1].state==G_IDLE);
    close_range();game.fighter[0].x=344;ticks(4,G_X,G_RIGHT);
    assert(game.fighter[1].state==G_BLOCK&&game.fighter[1].hp==141&&game.fighter[1].lift==0);
    close_range();game.fighter[0].state=G_PUNCH;game.fighter[0].age=6;
    game.fighter[1].state=G_JUMP;game.fighter[1].age=10;game.fighter[1].lift=12;
    GameStep(0,0);assert(game.fighter[1].state==G_FALL&&game.fighter[1].lift>=12);
    assert(game.fighter[1].hp==139&&game.jump_dx[1]==2);
    close_range();game.fighter[0].state=G_JUMP;game.fighter[0].age=10;game.fighter[0].lift=12;
    game.fighter[1].state=G_PUNCH;game.fighter[1].age=6;
    GameStep(0,0);assert(game.fighter[0].state==G_FALL&&game.jump_dx[0]==-2);
    assert(GamePose(0)==64+ReactionFrameAt(0,2,0).pose);
    for(unsigned state=G_FALL;state<=G_RISE;state++){
        close_range();game.fighter[1].state=state;game.fighter[1].age=4;
        game.reaction[1]=ReactionBegin(0,0,0,1,7);game.reaction[1].vy=0;
        game.fighter[0].state=G_PUNCH;game.fighter[0].age=6;
        game.projectile[0]=(Projectile){381,1,0,50};
        GameStep(0,G_A|G_X);
        assert(game.fighter[1].hp==G_MAX_HP&&game.projectile[0].active&&!game.hitstop);
    }
    for(unsigned guard=0;guard<2;guard++){
        close_range();game.fighter[1].state=G_RISE;game.fighter[1].age=1;
        game.fighter[0].state=G_PUNCH;game.fighter[0].age=5;
        Step(0,0);assert(game.fighter[1].state==G_RISE&&!game.fighter[1].age);
        Step(0,guard?G_RIGHT:0);assert(game.fighter[1].hp==(guard?G_MAX_HP:139));
    }
    close_range();game.fighter[0].x=344;game.fighter[1].hp=12;ticks(4,G_X,0);
    assert(game.fighter[1].state==G_KO&&!game.fighter[1].lift&&game.hitstop);
    assert(game.round_delay==120); /* lethal launch preserves impact pause inside slowdown */
    GameReset();game.fighter[0].x=28;game.fighter[1].x=160;
    GameStep(0,0);assert(game.fighter[1].x-game.fighter[0].x==112);
    Step(G_RIGHT,G_LEFT);assert(game.fighter[1].x-game.fighter[0].x==108);
    GameReset();game.fighter[0].x=160;game.fighter[1].x=28;
    GameStep(0,0);assert(game.fighter[0].x-game.fighter[1].x==112);
    GameReset();game.fighter[0].x=64;game.fighter[1].x=176;
    game.projectile[0]=(Projectile){204,1,0,90};GameStep(0,0);
    assert(game.fighter[1].hp==133&&game.fighter[1].x-game.fighter[0].x==112);
    puts("PASS: shared-screen knockback limit;  uppercut and air-hit knockdowns, protected fall/floor/get-up, wake-up guard and lethal launch;  active-window pose alignment;  fixed jump drift, air/low separation, hit/block stop, frozen simulation, buffered cancel inputs, wall recoil;  contact cancels, block cancels, mirrored motion cancels, early whiff cancels, expired windows and occupied-projectile restrictions;  crouching, low attacks, high/low guards, crouch chip, KO poses;  normals, movement, blocking, trades, jumps, rounds, CPU, rollover, mirrored motions, motion timeout, fireballs, clashes, chip, one-projectile limit, uppercut invulnerability and recovery");
}
