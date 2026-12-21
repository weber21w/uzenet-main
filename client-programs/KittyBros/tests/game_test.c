#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BTN_A 4
#define BTN_B 8
#include "../game.h"
static const uint16_t none[CAT_PLAYERS]={0,0};
static void frame(void) { updateGame(none,none); }
static Enemy pest(uint8_t kind,int x,int top) {
    Enemy e={.body={x*16,(top-16)*16,0,0,1},.active=1,.kind=kind,.direction=1}; return e;
}
int main(void) {
    newGame(4); spawnTimer=10000;
    for(int i=0;i<4;i++) { assert(cats[i].lives==3); cats[i].invulnerable=0; }
    int x[4]; for(int i=0;i<4;i++) x[i]=cats[i].body.x;
    const uint16_t fourHeld[4]={BTN_RIGHT,BTN_LEFT,BTN_RIGHT,BTN_LEFT};
    for(int i=0;i<12;i++) updateGame(fourHeld,none);
    for(int i=0;i<4;i++) assert(cats[i].body.x!=x[i]);
    cats[2].body=(Body){100*16,184*16,16,0,1}; cats[3].body=cats[2].body; cats[3].body.x+=2*16;
    collideCatPair(2,3); assert(abs(deltaX(cats[2].body.x,cats[3].body.x))==19*16);
    for(int i=0;i<4;i++) { hurtCat(i); assert(cats[i].lives==2 && cats[i].death==60); }
    newGame(2); assert(!cats[2].lives && !cats[3].lives);
    // Overlapping walkers separate once and move apart after their turn pause.
    for(int seam=0;seam<2;seam++) {
        newGame(1); spawnTimer=10000;
        enemies[0]=pest(RAT,seam?254:100,56);
        enemies[1]=pest(RAT,seam?2:103,56); enemies[1].direction=-1;
        updateEnemies();
        assert(abs(deltaX(enemies[0].body.x,enemies[1].body.x))==8*16);
        assert(enemies[0].direction==-1 && enemies[1].direction==1);
        for(int i=0;i<36;i++) updateEnemies();
        assert(abs(deltaX(enemies[0].body.x,enemies[1].body.x))>8*16);
    }
    newGame(1); coinBurst(100,80); coinBurst(120,90);
    assert(sparkles[0].time==18 && sparkles[1].time==18);
    for(int i=0;i<18;i++) frame();
    assert(!sparkles[0].time && !sparkles[1].time);
    newGame(2);
    assert(wave==1 && quota==3 && spawnTimer==55 && bell==3);
    assert(cats[0].lives==3 && cats[1].lives==3);
    Body b={0,(FLOOR-16)*16,-16,0,1}; physics(&b,1);
    assert(b.x==255*16 && b.grounded);
    b=(Body){24*16,35*16,0,64,0}; physics(&b,0); physics(&b,0);
    assert(b.y==40*16 && b.grounded);
    // Exact 28-sample ascent and its 55-pixel apex in an open gap.
    newGame(1); cats[0].body=(Body){124*16,88*16,0,0,1};
    moveCat(0,BTN_A,BTN_A);
    for(unsigned i=1;i<sizeof(jumpPath);i++) moveCat(0,0,0);
    assert(cats[0].body.y==(88-55)*16 && !cats[0].rise);
    // Holding jump across a complete landing starts another jump without an edge.
    newGame(1); spawnTimer=10000;
    cats[0].body=(Body){124*16,184*16,0,0,1}; bell=0;
    int jumps=0;
    for(int i=0;i<150;i++) {
        moveCat(0,BTN_A,0);
        if(cats[0].rise==2) jumps++;
    }
    assert(jumps>=2);
    cats[0].body=(Body){124*16,184*16,0,0,1};
    moveCat(0,0,BTN_A); assert(!cats[0].rise); // edge alone is not held A
    // Airborne left/right input cannot change the takeoff direction.
    cats[0].body=(Body){124*16,33*16,0,0,0};
    cats[0].stage=3; cats[0].body.vx=16;
    int oldX=cats[0].body.x; moveCat(0,BTN_LEFT,0);
    assert(cats[0].body.x>oldX && cats[0].body.vx>0);
    // A reversal has an eight-frame skid at full speed before restarting.
    newGame(1); cats[0].body.x=24*16; cats[0].body.vx=16; cats[0].stage=3;
    for(int i=0;i<7;i++) { moveCat(0,BTN_LEFT,0); assert(cats[0].body.vx>=0); }
    moveCat(0,BTN_LEFT,0); assert(!cats[0].stage);
    moveCat(0,BTN_LEFT,0); assert(cats[0].body.vx<0);
    newGame(1); spawnTimer=10000; enemies[0]=pest(HOPPER,24,56);
    for(unsigned i=0;i<sizeof(hopperPath);i++) updateEnemies();
    assert(enemies[0].body.y==27*16 && !enemies[0].hopRise);
    // NTSC base cadence: rats/rabbits every three frames, dogs every two.
    for(int kind=RAT;kind<=HOPPER;kind++) {
        newGame(1); spawnTimer=10000;
        enemies[0]=pest(kind,80,104); enemies[0].grace=255;
        for(int i=0;i<30;i++) updateEnemies();
        assert(enemies[0].body.x==(80+(kind==DOG?15:10))*16);
    }
    // Last rat/dog forces top cadence; rabbit retains its own speed tier.
    for(int kind=RAT;kind<=HOPPER;kind++) {
        newGame(1); spawnTimer=10000; defeated=quota-1;
        enemies[0]=pest(kind,80,104); enemies[0].grace=255;
        for(int i=0;i<12;i++) updateEnemies();
        assert(enemies[0].body.x==(80+(kind==HOPPER?4:12))*16);
    }
    // Head bump and the 14-frame pause before falling.
    newGame(1); enemies[0]=pest(RAT,24,152);
    cats[0].body=(Body){24*16,163*16,0,0,0}; cats[0].rise=1;
    moveCat(0,0,0); assert(cats[0].body.y==160*16 && cats[0].headDelay==14);
    assert(enemies[0].stun==504);
    for(int i=0;i<14;i++) moveCat(0,0,0);
    assert(cats[0].body.y==160*16);
    moveCat(0,0,0); assert(cats[0].body.y>160*16);
    // Second bump rights a flipped enemy. Dogs require two separate hits.
    Enemy e=pest(DOG,24,56); stunEnemy(&e); assert(e.hits==1 && !e.stun);
    e.body.grounded=1; stunEnemy(&e); assert(e.stun==464);
    stunEnemy(&e); assert(!e.stun && e.angry);
    // Eligible bumps award ten; empty bumps and the dog's first anger do not.
    newGame(1); enemies[0]=pest(RAT,24,56); bump(28,56);
    assert(cats[0].score==10);
    enemies[0].body.y=40*16; enemies[0].body.grounded=1; bump(28,56);
    assert(cats[0].score==20 && !enemies[0].stun);
    newGame(1); bump(28,56); assert(cats[0].score==0);
    enemies[0]=pest(DOG,24,56); bump(28,56); assert(cats[0].score==0 && enemies[0].hits);
    enemies[0].body.y=40*16; enemies[0].body.grounded=1; bump(28,56);
    assert(cats[0].score==10 && enemies[0].stun);
    // Bell ignores airborne actors, preserves the two-hit dog rule.
    newGame(1); enemies[0]=pest(DOG,24,56); enemies[1]=pest(RAT,180,56);
    enemies[1].body.grounded=0;
    b=(Body){124*16,184*16,0,-64,1}; physics(&b,1);
    assert(bell==2 && enemies[0].hits==1 && !enemies[0].stun && !enemies[1].stun);
    b=(Body){124*16,184*16,0,-64,1}; enemies[0].body.grounded=1; physics(&b,1);
    assert(bell==1 && enemies[0].stun);
    nextWave(); assert(wave==2 && quota==5 && bell==1);
    nextWave(); assert(wave==3 && bonus && bonusMask==1023 && bell==3);
    // One coin can be claimed only once, even by overlapping teammates.
    newGame(2); wave=2; nextWave();
    cats[0].body=(Body){52*16,16*16,0,0,0}; cats[1].body=cats[0].body;
    updateBonus(); assert(defeated==1 && cats[0].score==800 && cats[1].score==0);
    updateBonus(); assert(defeated==1);
    bonusTimer=1; updateBonus(); assert(phaseDone);
    // Kicking scores once; the enemy leaves through the kick/fall/splash states.
    newGame(2); spawnTimer=10000;
    enemies[0]=pest(RAT,24,FLOOR); enemies[0].stun=100;
    cats[1].body=cats[0].body;
    frame(); assert(defeated==1 && cats[0].score==800 && cats[1].score==0);
    assert(enemies[0].kind==RAT && enemies[0].active==ACTOR_KICKED);
    kick(&cats[1],&enemies[0]); assert(defeated==1 && cats[1].score==0);
    int waited=0;
    while(enemies[0].active!=ACTOR_SPLASH && waited++<100) updateEnemies();
    assert(enemies[0].active==ACTOR_SPLASH && enemies[0].body.y==200*16);
    for(int i=0;i<SPLASH_FRAMES-1;i++) updateEnemies();
    assert(enemies[0].active==ACTOR_SPLASH && enemies[0].kind==RAT);
    updateEnemies(); assert(enemies[0].active==ACTOR_WALK && enemies[0].kind==TOKEN);
    assert(cats[0].score==800 && phaseDone==PHASE_PLAYING);
    cats[0].body=enemies[0].body; updateEnemies();
    assert(!enemies[0].active && cats[0].score==1600);
    newGame(1); // fresh combo and score for the combo award checks below
    e=pest(RAT,50,56); kick(&cats[0],&e); assert(cats[0].score==800);
    e=pest(RAT,50,56); kick(&cats[0],&e); assert(cats[0].score==2400);
    e=pest(RAT,50,56); kick(&cats[0],&e); assert(cats[0].score==4800);
    addScore(&cats[0],15200); assert(cats[0].extraLife && cats[0].lives==4);
    addScore(&cats[0],800); assert(cats[0].lives==4);
    // The full kick motion program ignores platforms and wraps horizontally.
    newGame(1); e=pest(RAT,250,56); cats[0].body.vx=-16;
    int kickX=250,kickY=40;
    kick(&cats[0],&e);
    for(unsigned i=0;i<sizeof(kickPath)/sizeof(kickPath[0]);i++) {
        kickY+=(int8_t)pgm_read_byte(&kickPath[i][0]);
        kickX=(kickX+(int8_t)pgm_read_byte(&kickPath[i][1]))%256;
        assert(e.body.x==kickX*16 && e.body.y==kickY*16 && e.active==ACTOR_KICKED);
        updateKicked(&e);
    }
    // Last kick freezes play, suppresses tokens, and waits for the splash.
    newGame(1); spawnTimer=10000; defeated=quota-1;
    enemies[0]=pest(RAT,100,152); enemies[0].stun=100;
    cats[0].body=enemies[0].body;
    frame(); assert(phaseDone==PHASE_CLEARING && enemies[0].active==ACTOR_KICKED);
    int frozenX=cats[0].body.x,frozenY=cats[0].body.y;
    const uint16_t rightJump[CAT_PLAYERS]={BTN_RIGHT|BTN_A,0};
    int clearingFrames=0;
    while(phaseDone!=PHASE_READY && clearingFrames++<150) {
        updateGame(rightJump,none);
        assert(cats[0].body.x==frozenX && cats[0].body.y==frozenY);
        assert(enemies[0].kind!=TOKEN);
    }
    assert(phaseDone==PHASE_READY && !enemies[0].active && clearingFrames>15);
    // An online session can begin after arbitrary offline history identically.
    campLevel[0]=3; campLevel[1]=2; bonusTimer=123; bumpOwner=1;
    enemies[3]=pest(DOG,99,152); enemies[3].angry=2;
    newGame(2);
    assert(!campLevel[0] && !campLevel[1] && !bonusTimer && !bumpOwner);
    for(int i=0;i<ENEMIES;i++) assert(!enemies[i].active && !enemies[i].angry && !enemies[i].body.x);
    // Death animation precedes respawn, followed by a temporary top platform.
    newGame(1); cats[0].invulnerable=0; hurtCat(0);
    assert(cats[0].lives==2 && cats[0].death==60 && !cats[0].respawn);
    for(int i=0;i<60;i++) moveCat(0,0,0);
    assert(cats[0].respawn==255 && cats[0].body.y==16*16);
    moveCat(0,BTN_RIGHT,0); assert(!cats[0].respawn && cats[0].invulnerable==60);
    // Player contact now separates the actors rather than letting them pass through.
    newGame(2); cats[1].body=cats[0].body; cats[1].body.x+=2*16;
    collideCats(); assert(abs(cats[0].body.x-cats[1].body.x)==19*16);
    newGame(2); cats[0].body.x=254*16; cats[1].body.x=2*16;
    collideCats(); assert(abs(deltaX(cats[0].body.x,cats[1].body.x))==19*16);
    assert(cats[0].body.x>=0 && cats[0].body.x<256*16);
    assert(cats[1].body.x>=0 && cats[1].body.x<256*16);
    newGame(1); spawnTimer=10000; cats[0].invulnerable=0;
    cats[0].body=(Body){254*16,40*16,0,0,1}; enemies[0]=pest(RAT,2,56);
    updateEnemies(); assert(cats[0].death); // contact across x=255/0
    newGame(1); e=pest(RAT,24,FLOOR);
    cats[0].body.x=e.body.x+9*16; assert(touchesEnemy(&cats[0],&e));
    cats[0].body.x=e.body.x+10*16; assert(!touchesEnemy(&cats[0],&e));
    cats[0].body.x=e.body.x; cats[0].body.y=e.body.y+7*16; assert(touchesEnemy(&cats[0],&e));
    cats[0].body.y=e.body.y+8*16; assert(!touchesEnemy(&cats[0],&e));
    e.kind=DOG; assert(touchesEnemy(&cats[0],&e));
    cats[0].body.y=e.body.y+9*16; assert(!touchesEnemy(&cats[0],&e));
    // Ice freezes the middle platform after its warning, and changes friction.
    newGame(1); wave=9; ice.active=1; ice.freeze=1; ice.target=2;
    updateEnvironment(); assert(frozenMask&(1<<2));
    cats[0].body=(Body){100*16,88*16,16,0,1}; cats[0].stage=3;
    moveCat(0,BTN_LEFT,0); assert(cats[0].skid==27);
    // A platform bump removes the freezing critter and awards 500 points.
    ice=(Ice){.body={100*16,88*16,0,0,1},.active=1}; bumpOwner=0;
    bump(104,104); assert(!ice.active && cats[0].score==500);
    // The bouncing hazard can hurt, while a timed bump clears it.
    newGame(1); cats[0].invulnerable=0;
    hazards[1]=(Hazard){.x=cats[0].body.x+4*16,.y=cats[0].body.y+8*16,.dx=1,.dy=1,.active=1,.timer=100};
    updateEnvironment(); assert(cats[0].death);
    hazards[0]=(Hazard){.x=24*16,.y=148*16,.active=1,.timer=100}; bumpOwner=0;
    bump(24,152); assert(!hazards[0].active && cats[0].score==1000);
    // Long unattended runs keep enemies inside the playfield and respect spawn limits.
    for(uint8_t phase=1;phase<=23;phase++) {
        newGame(1); wave=phase-1; nextWave();
        if(bonus) continue;
        for(int n=0;n<12000;n++) {
            frame(); assert(spawned<=quota && defeated<=quota);
            for(int i=0;i<ENEMIES;i++) if(enemies[i].active) {
                assert(enemies[i].body.x>=0 && enemies[i].body.x<256*16);
                assert(enemies[i].body.y>=0 && enemies[i].body.y<=(FLOOR-16)*16);
            }
        }
    }
    puts("PASS: NTSC jump, skid, air momentum, hopping, bumps, recovery, grounded bell, phases, bonus, scoring, lives, respawn, player collisions, ice, hazards, 23-phase soak");
}
