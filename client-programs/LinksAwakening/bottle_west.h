/* West key room: four original traps, two circling Keese, and the paired lock.
 * Store only fractions/speeds in SPI; Actor supplies position/state/countdown.
 * This room shares transient SPI with the Stalfos room, never persistent flags. */
#define BOTTLE_WEST_MOTION 0x0fccU
static u8 bottle_lock_pending;
static u8 BottleTrapContact(void *motion);
#define SPIKE_COLLISION(e) BottleTrapContact(e)
#include "bottle_trap_ai.h"
#define TRAP_PHYSICS(x,y) physics[((y)>>4)*10+((x)>>4)]
#define TRAP_FINE(f,x,y) (!!(pgm_read_byte(dungeon_fine_collision+(f)-0x80)&(1<<((((y)&8)>>2)|(((x)&8)>>3)))))
#include "bottle_trap_collision.h"
static u8 BottleTrapContact(void *motion){return BottleTrapCollision(motion);}
static void BottleKeeseWall(void *motion);
#define KEESE_BACKGROUND(e) BottleKeeseWall(e)
#define KEESE_RANDOM() BottleRandom()
#include "bottle_keese_ai.h"
static s16 BottleCoordinate(u8 value){return value>=240?(s8)value:value;}
static u8 BottleOutside(s16 x,s16 y){return x<0 || x>=160 || y<0 || y>=128;}
static void BottleKeeseWall(void *motion){
    BottleKeeseMotion *e=motion;Actor *old=actors+bottle_index+1;
    if(e->vx && BottleOutside(BottleCoordinate(e->x)+(e->vx<0?2:13),BottleCoordinate(e->y)+8))e->x=old->x;
    if(e->vy && BottleOutside(BottleCoordinate(e->x)+8,BottleCoordinate(e->y)+(e->vy<0?2:13)))e->y=old->y;
}
static u8 BottleLockMask(void){return world_room==BOTTLE_TORCH_ROOM?2:1;}
static void BottleWestLoad(void){
    bottle_lock_pending=0;
    if(interior!=241)return;
    if(world_room==BOTTLE_WEST_ROOM){
        memset(sprite,0,26);SpiRamWriteFrom(1,BOTTLE_WEST_MOTION,sprite,26);
        for(u8 i=0;i<entity_count;++i){actors[i+1].hp=i<4?4:1;actors[i+1].dir=actors[i+1].frame=0;}
    }else if(world_room!=BOTTLE_TORCH_ROOM)return;
    if(BottleStatus(world_room)&BottleLockMask()){
        bottle_lock_pending=3;u8 cell=world_room==BOTTLE_TORCH_ROOM?30:39;
        physics[cell]=0x7e;physics[cell+10]=0x7f;
    }
}
static void BottleLockFrame(void){
    if(interior!=241 || exploration || world_room!=BOTTLE_TORCH_ROOM || jump_time ||
       !(previous_buttons&BTN_LEFT) || actors[0].x>13 || actors[0].y<39 || actors[0].y>66 ||
       (BottleStatus(world_room)&2))return;
    u16 at=BOTTLE_KEYS+selection;u8 count=SpiRamReadU8(1,at);if(!count)return;
    SpiRamWriteU8(1,at,count-1);BottleStatusSet(BOTTLE_TORCH_ROOM,0x42);BottleStatusSet(BOTTLE_WEST_ROOM,0x41);
    bottle_lock_pending=3;physics[30]=0x7e;physics[40]=0x7f;Sfx(SFX_TREASURE);
}
static u8 BottleLockPaint(void){
    if(interior!=241 || !bottle_lock_pending)return 0;
    u8 i=(bottle_lock_pending&1)?0:1;bottle_lock_pending&=~(1<<i);
    u8 cell=(world_room==BOTTLE_TORCH_ROOM?30:39)+i*10;
    PatchObject(cell,BOTTLE_LOCK_PATCH+(u16)(2+i)*132);return 1;
}
static void BottleWestDamage(Actor *e,u8 loss){
    if(jump_time || invincible || !Near(actors[0].x,actors[0].y,e->x,e->y,12) ||
       (loss==1 && shield_use && Facing(actors,e)))return;
    actors[0].hp=actors[0].hp>loss?actors[0].hp-loss:0;invincible=60;Sfx(SFX_HURT);OpeningHud();
}
static void BottleWestTrap(Actor *e,u8 i){
    BottleTrapMotion *m=(BottleTrapMotion*)(void*)sprite;
    m->x=e->x;m->y=e->y;m->dir=e->dir&3;m->state=e->dir>>2;m->timer=e->frame;
    SpiRamReadInto(1,BOTTLE_WEST_MOTION+i*4,sprite+2,4);
    SpiRamReadInto(0,OPENING_ENTITIES+1+(u16)i*3,sprite+9,2);
    if(m->timer)--m->timer;u8 sound=BottleTrapStep(m,actors[0].x,actors[0].y);
    e->x=m->x;e->y=m->y;e->dir=(m->state<<2)|m->dir;e->frame=m->timer;
    SpiRamWriteFrom(1,BOTTLE_WEST_MOTION+i*4,sprite+2,4);
    if(sound)Sfx(sound==1?SFX_ARROW:SFX_POKE);
    BottleWestDamage(e,2);
}
static void BottleWestKeese(Actor *e,u8 i){
    u8 x,y;Sword(&x,&y);
    u8 burn=(cut_time&128) && (cut_time&31)<16 && (SpiRamReadU8(1,POWDER_ENEMIES+3)&2) &&
        Near(cut_effect,SpiRamReadU8(1,POWDER_Y),e->x,e->y,13);
    if(burn || (attack && Near(x,y,e->x,e->y,13))){
        e->hp=0;e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;e->frame=16;Sfx(burn?SFX_BURN:SFX_HIT);return;
    }
    BottleKeeseMotion *m=(BottleKeeseMotion*)(void*)sprite;u16 at=BOTTLE_WEST_MOTION+16+(i-4)*5;
    m->x=e->x;m->y=e->y;m->state=(e->dir>>4)&1;m->timer=e->frame;m->angle=e->dir&15;m->spin=e->dir&32?-1:1;
    SpiRamReadInto(1,at,sprite+2,4);m->turn=SpiRamReadU8(1,at+4);bottle_index=i;
    if(m->timer)--m->timer;BottleKeeseStep(m,actors[0].x,actors[0].y,opening_tick);
    e->x=m->x;e->y=m->y;e->frame=m->timer;e->dir=m->angle|(m->state<<4)|(m->spin<0?32:0)|(m->variant<<6);
    SpiRamWriteFrom(1,at,sprite+2,4);SpiRamWriteU8(1,at+4,m->turn);BottleWestDamage(e,1);
}
