/* Room35's two source Spiked Beetles. Transient motion reuses the dungeon
 * room buffer; defeated actors participate in the six-room source cache. */
static u8 BottleSpikedBackground(void *motion);
#define SPIKED_RANDOM() BottleRandom()
#define SPIKED_BACKGROUND(e) BottleSpikedBackground(e)
#include "bottle_spiked_ai.h"
#include "bottle_spiked_combat.h"
#define BOTTLE_SPIKED_STRIDE 17
static u8 BottleSpikedBackground(void *motion){
    BottleSpikedMotion *e=motion;Actor *a=actors+bottle_index+1;u8 fall;
    BottleBeetleMotion m={e->x,e->y,e->xf,e->yf,e->vx,e->vy,0};
    u8 mask=BottleBeetleCollision(&m,a->x,a->y,e->ignore,&fall);e->x=m.x;e->y=m.y;
    return mask;
}
static void BottleSpikedLoad(void){
    if(interior!=241 || world_room!=BOTTLE_SPIKED_ROOM)return;
    for(u8 i=0;i<2;++i){
        BottleSpikedMotion m;memset(&m,0,sizeof(m));m.hitbox=128;m.options=8;
        SpiRamWriteFrom(1,BOTTLE_WEST_MOTION+i*BOTTLE_SPIKED_STRIDE,(u8*)&m+2,15);
        actors[i+1].hp=(bottle_clear_mask&(1<<i))?0:2;actors[i+1].dir=actors[i+1].frame=0;
        if(!actors[i+1].hp)actors[i+1].stun=0;
    }
}
static void BottleSpikedActor(Actor *e,u8 i){
    BottleSpikedMotion m;m.x=e->x;m.y=e->y;u16 at=BOTTLE_WEST_MOTION+i*BOTTLE_SPIKED_STRIDE;
    SpiRamReadInto(1,at,(u8*)&m+2,15);bottle_index=i;u8 state=m.state;
    e->dir=m.variant;e->frame=m.z;if(m.timer)--m.timer;
    if(m.ignore){
        m.vx=m.vy=0;--m.ignore;
        SpiRamReadInto(1,at+15,sprite,2);m.vx=(s8)sprite[0];m.vy=(s8)sprite[1];
        StalfosCoordinate(&m.x,&m.xf,m.vx);StalfosCoordinate(&m.y,&m.yf,m.vy);
        BottleSpikedBackground(&m);m.vx=m.vy=0;
    }else{
        if(!jump_time && !invincible && ((opening_tick^i)&1) && BottleSpikedTouch(&m,actors[0].x,actors[0].y)){
            if(actors[0].hp)--actors[0].hp;invincible=60;Sfx(SFX_HURT);OpeningHud();
        }
        u8 box[5],sword=BottleSouthSwordBox(box);
        if(sword && BottleMoblinRect(actors[0].x+box[1],actors[0].y+box[3],box[2],box[4],m.x+8,m.y+8-m.z,5,5)){
            if(m.hitbox&128){m.ignore=16;SpiRamWriteU8(1,at+15,0);SpiRamWriteU8(1,at+16,0);Sfx(SFX_POKE);}
            else{
                --e->hp;Sfx(SFX_HIT);
                if(!e->hp){BottleHistoryDefeat(i);e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;e->frame=16;return;}
                StalfosVector((s8)(m.x-actors[0].x),(s8)(m.y-actors[0].y),48,(s8*)sprite,(s8*)(sprite+1));
                SpiRamWriteFrom(1,at+15,sprite,2);m.ignore=10;
            }
        }else if(!sword && shield_use && !jump_time && BottleSpikedShield(&m,actors[0].x,actors[0].y,actors[0].dir^3)){
            BottleSpikedFlip(&m,actors[0].dir^3);Sfx(SFX_POKE);
        }
        /* hActiveEntityState is captured before generic weapon collision in
         * the source; a shield changes the stored state for the NEXT field. */
        BottleSpikedBodyState(&m,state);BottleSpikedDispatch(&m,state,actors[0].x,actors[0].y,opening_tick);
    }
    e->x=m.x;e->y=m.y;SpiRamWriteFrom(1,at,(u8*)&m+2,15);
}
static void BottleSpikedDraw(Actor *e,u8 i){
    if(e->frame && !((opening_tick^i)&1))Draw(e->x+4,e->y+10,228);
    Draw(e->x,e->y-e->frame,224+e->dir);
}
#include "bottle_spiked_door.h"
