/* Original Bottle Stalfos movement. Transient motion lives in SPI RAM so the
 * field image retains its small AVR stack reserve. sprite is idle during AI. */
#define BOTTLE_STATE 0x0f60U
#define BOTTLE_KEYS (BOTTLE_STATE+1)
#define BOTTLE_FLAGS (BOTTLE_STATE+4)
#define BOTTLE_SWITCH 0x0fc4U
#define BOTTLE_RANDOM 0x0fc7U
#define BOTTLE_MOTION 0x0fe0U
static u8 bottle_index,bottle_collision;
static u8 BottleRandom(void){
    u8 r=SpiRamReadU8(1,BOTTLE_RANDOM);if(!r)r=0xa7;
    r^=r<<3;r^=r>>5;r^=r<<1;SpiRamWriteU8(1,BOTTLE_RANDOM,r);return r;
}
#define STALFOS_RANDOM() BottleRandom()
#define STALFOS_PHYSICS(x,y) physics[((y)>>4)*10+((x)>>4)]
#define STALFOS_FINE(f,x,y) (!!(pgm_read_byte(dungeon_fine_collision+(f)-0x80)&(1<<((((y)&8)>>2)|(((x)&8)>>3)))))
#define STALFOS_SWITCH_STATE() SpiRamReadU8(1,BOTTLE_SWITCH+selection)
#define STALFOS_COLLISIONS(e) bottle_collision
#define STALFOS_BACKGROUND(e) (bottle_collision=StalfosBackground(e,actors[bottle_index+1].x,actors[bottle_index+1].y,opening_tick))
#include "stalfos_ai.h"
static void BottleStalfosLoad(void){
    if(SpiRamReadU8(1,BOTTLE_STATE)!=0xa7){
        for(u8 i=1;i<104;++i)SpiRamWriteU8(1,BOTTLE_STATE+i,0);
        SpiRamWriteU8(1,BOTTLE_STATE,0xa7);
    }
    if(world_room!=BOTTLE_STALFOS_ROOM)return;
    memset(sprite,0,sizeof(StalfosMotion)*2);
    SpiRamWriteFrom(1,BOTTLE_MOTION,sprite,sizeof(StalfosMotion)*2);
    /* DB blocks initially lie below the floor. */
    if(!STALFOS_SWITCH_STATE())for(u8 i=0;i<80;++i)if(physics[i]==4)physics[i]=0;
}
static void BottleStalfos(Actor *e,u8 i){
    StalfosMotion *m=(StalfosMotion*)(void*)sprite;
    SpiRamReadInto(1,BOTTLE_MOTION+i*sizeof(*m),m,sizeof(*m));
    m->x=e->x;m->y=e->y;bottle_index=i;
    if(e->frame)--e->frame;
    else if(attack && !(e->stun==30 && m->timer)){
        u8 x,y;Sword(&x,&y);
        if(Near(x,y,e->x,e->y-m->z,13)){
            --e->hp;e->frame=16;Sfx(SFX_HIT);
            if(!e->hp){e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;return;}
        }
    }
    if(!e->frame){
        if(m->timer)--m->timer;
        if(m->private_timer)--m->private_timer;
        if(e->stun==26)StalfosAggressiveStep(m,actors[0].x,actors[0].y,opening_tick,i);
        else StalfosEvasiveStep(m,actors[0].x,actors[0].y,opening_tick,!!(previous_buttons&(BTN_A|BTN_B)));
        e->x=m->x;e->y=m->y;
    }
    SpiRamWriteFrom(1,BOTTLE_MOTION+i*sizeof(*m),m,sizeof(*m));
    if(!jump_time && !m->z && !invincible && Near(actors[0].x,actors[0].y,e->x,e->y,12)){
        if(actors[0].hp)--actors[0].hp;invincible=60;Sfx(SFX_HURT);OpeningHud();
    }
}
static void BottleStalfosDraw(Actor *e,u8 i){
    u8 z=SpiRamReadU8(1,BOTTLE_MOTION+i*sizeof(StalfosMotion)+6);
    u8 pose=SpiRamReadU8(1,BOTTLE_MOTION+i*sizeof(StalfosMotion)+11);
    if(z && !((opening_tick^i)&1))Draw(e->x+4,e->y+10,231);
    Draw(e->x,e->y-z,224+(e->stun==30?3:0)+pose);
}
