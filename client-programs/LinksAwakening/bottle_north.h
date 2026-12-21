/* North of the west key room: Hardhat Beetle, pit arena and Stone Beak. */
#define BOTTLE_BEETLE_MOTION 0x0fccU
static u8 bottle_chest_pending,bottle_beak_hold;
static u8 BottleBeetleContact(void *motion);
#define BEETLE_BACKGROUND(e) BottleBeetleContact(e)
#define BEETLE_RANDOM() BottleRandom()
#include "bottle_beetle_ai.h"
#define BEETLE_PHYSICS(x,y) physics[((y)>>4)*10+((x)>>4)]
#define BEETLE_FINE(f,x,y) (!!(pgm_read_byte(dungeon_fine_collision+(f)-0x80)&(1<<((((y)&8)>>2)|(((x)&8)>>3)))))
#include "bottle_beetle_collision.h"
static u8 BottleBeetleContact(void *motion){
    u8 fall;Actor *e=actors+1;
    u8 mask=BottleBeetleCollision(motion,e->x,e->y,e->frame,&fall);
    if(fall){e->hp=0;e->stun=DROP_POOF;e->frame=16;Sfx(SFX_SPLASH);}
    return mask;
}
static void BottleNorthLoad(void){
    bottle_chest_pending=bottle_beak_hold=0;
    if(interior!=241 || world_room!=BOTTLE_NORTH_ROOM)return;
    memset(sprite,0,6);SpiRamWriteFrom(1,BOTTLE_BEETLE_MOTION,sprite,6);
    actors[1].hp=4;actors[1].dir=actors[1].frame=0;
    if(BottleStatus(world_room)&16)bottle_chest_pending=1;
}
static void BottleNorthBeetle(Actor *e){
    BottleBeetleMotion *m=(BottleBeetleMotion*)(void*)sprite;
    m->x=e->x;m->y=e->y;SpiRamReadInto(1,BOTTLE_BEETLE_MOTION,sprite+2,4);
    if(e->frame){
        --e->frame;s8 vx=m->vx,vy=m->vy;
        SpiRamReadInto(1,BOTTLE_BEETLE_MOTION+4,sprite+4,2);
        StalfosCoordinate(&m->x,&m->xf,m->vx);StalfosCoordinate(&m->y,&m->yf,m->vy);
        BottleBeetleContact(m);m->vx=vx;m->vy=vy;
    }else{
        u8 x,y;Sword(&x,&y);
        if(!jump_time && ((attack==14 && Near(x,y,e->x,e->y,13)) ||
           (shield_use && Facing(actors,e) && Near(actors[0].x,actors[0].y,e->x,e->y,12)))){
            s8 rx,ry;StalfosVector((s8)(actors[0].x-e->x),(s8)(actors[0].y-e->y),attack?48:24,&rx,&ry);
            sprite[7]=-rx;sprite[8]=-ry;SpiRamWriteFrom(1,BOTTLE_BEETLE_MOTION+4,sprite+7,2);
            e->frame=attack?10:8;Sfx(SFX_POKE);
        }
        BottleBeetleStep(m,actors[0].x,actors[0].y,opening_tick,0);e->dir=m->variant;
        BottleWestDamage(e,1);
    }
    e->x=m->x;e->y=m->y;SpiRamWriteFrom(1,BOTTLE_BEETLE_MOTION,sprite+2,4);
}
static u8 BottleNorthPaint(void){
    if(interior!=241 || world_room!=BOTTLE_NORTH_ROOM || !bottle_chest_pending)return 0;
    bottle_chest_pending=0;PatchObject(24,16000U+132);physics[24]=0x60;return 1;
}
static u8 BottleNorthInteract(u16 pressed){
    Actor *a=actors;
    if(exploration || interior!=241 || world_room!=BOTTLE_NORTH_ROOM || !(pressed&BTN_A) ||
       a->dir!=1 || !Near(a->x,a->y,64,48,10))return 0;
    if(BottleStatus(world_room)&16)return 1;
    BottleStatusSet(world_room,16);bottle_chest_pending=1;bottle_beak_hold=1;attack=0;
    ScrollWait(1);dialogue=254;OpeningRender();MusicEvent(0x10);
    SpiRamReadInto(0,16528U+128,sprite,32);SpiRamWriteFrom(1,ROOM_TEXT+128,sprite,32);
    SpiRamReadInto(0,16528U,sprite,128);OpenRoomDialogue();return 1;
}

static void BottleNorthDraw(void){if(interior==241 && world_room==BOTTLE_NORTH_ROOM && bottle_beak_hold && dialogue)Draw(actors[0].x,actors[0].y-16,226);}
