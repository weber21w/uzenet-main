/* Bottle Grotto's original two-torch shutter and indestructible Spark. */
#include "bottle_ai.h"
#include "bottle_sword_ai.h"
#include "bottle_stalfos.h"
#include "bottle_progress.h"
#include "bottle_history.h"
#include "bottle_chest_backing.h"
static u8 bottle_timer[2],bottle_lit,bottle_gate,bottle_pending,bottle_darkness,bottle_palette_timer;
#include "bottle_west.h"
#include "bottle_north.h"
#include "bottle_east.h"
#include "bottle_mimic.h"
#include "bottle_south.h"
#include "bottle_button.h"
#include "bottle_spiked.h"
static u8 BottleDarkRoom(void){return interior==241 && (world_room==BOTTLE_TORCH_ROOM || world_room==BOTTLE_WEST_ROOM || world_room==BOTTLE_NORTH_ROOM);}
static void BottleLoad(void){
    bottle_timer[0]=bottle_timer[1]=bottle_lit=bottle_gate=bottle_pending=0;
    if(interior==241){
        if(SpiRamReadU8(1,BOTTLE_STATE)!=0xa7)for(u8 i=0;i<3;++i)BottleHistoryReset(i);
        BottleStalfosLoad();BottleKeyLoad();BottleHistoryLoad();
    }
    BottleWestLoad();BottleNorthLoad();BottleMimicLoad();BottleSwitchLoad();BottleSouthLoad();BottleButtonLoad();BottleSpikedLoad();
    if(!BottleDarkRoom())return;
    bottle_darkness=8;bottle_palette_timer=0;
    if(world_room==BOTTLE_TORCH_ROOM){entity_count=1;actors[1]=(Actor){32,13,128,1,22,0};}
}
static void BottleCast(void){
    if(!BottleDarkRoom())return;
    u8 cell=((SpiRamReadU8(1,POWDER_Y)+7)>>4)*10+((cut_effect+7)>>4);
    u8 i;
    if(world_room!=BOTTLE_TORCH_ROOM){if(cell!=53 && cell!=56)return;i=cell==56;}
    else{if(cell<34 || cell>35)return;i=cell-34;}
    if(!bottle_timer[i]){bottle_timer[i]=128;bottle_lit|=1<<i;bottle_pending|=1<<i;bottle_palette_timer=11;Sfx(SFX_TORCH);}
}
static void BottleFrame(void){
    BottleKeyFrame();BottleLockFrame();BottleSpikedDoorFrame();BottleSwitchFrame();BottleButtonFrame();
    if(!dialogue)bottle_beak_hold=0;
    if(!BottleDarkRoom() || exploration)return;
    if(!(opening_tick&3))for(u8 i=0;i<2;++i)if(bottle_timer[i] && !--bottle_timer[i]){bottle_lit&=~(1<<i);bottle_pending|=1<<i;bottle_palette_timer=11;}
    u8 target=(2-!!(bottle_lit&1)-!!(bottle_lit&2))*4;
    if(BottleLightStep(&bottle_darkness,&bottle_palette_timer,target))bottle_pending|=64;
    /* Match the source closing threshold: do not trap Link in an entry edge. */
    if(!bottle_gate && actors[0].x>=16 && actors[0].x<=128 && actors[0].y>=16 && actors[0].y<96){bottle_gate=1;bottle_pending|=16;}
    u8 solved=world_room==BOTTLE_TORCH_ROOM?bottle_lit==3:world_room==BOTTLE_NORTH_ROOM?!actors[1].hp:!actors[5].hp && !actors[6].hp;
    if(solved && bottle_gate==1){bottle_gate=2;bottle_pending|=16;Sfx(SFX_TREASURE);}
}
static void BottlePaint(void){
    BottleSwitchPaint();
    if(BottleSpikedDoorPaint() || BottleSouthPaint() || BottleButtonPaint())return;
    if(!BottleDarkRoom())return;
    if(BottleNorthPaint())return;
    if(!bottle_pending){if(!BottleNorthPaint())BottleLockPaint();return;}
    u8 index,cell;
    if(bottle_pending&64){
        bottle_pending&=~64;
        u8 level=bottle_darkness==8?0:bottle_darkness==0?2:bottle_darkness==2?3:1;
        SpiRamReadInto(0,(world_room==BOTTLE_NORTH_ROOM?BOTTLE_NORTH_PALETTES:world_room==BOTTLE_WEST_ROOM?BOTTLE_WEST_PALETTES:BOTTLE_PALETTES)+(u16)level*128,live_palette,128);return;
    }
    if(bottle_pending&3){
        u8 i=(bottle_pending&1)?0:1;bottle_pending&=~(1<<i);
        index=i+((bottle_lit&(1<<i))?2:0);cell=world_room!=BOTTLE_TORCH_ROOM?53+i*3:34+i;
    }else{
        index=(bottle_pending&16)?0:1;cell=world_room==BOTTLE_NORTH_ROOM?74+index:world_room==BOTTLE_WEST_ROOM?4+index:39+index*10;
        bottle_pending&=~(index?32:16);if(!index)bottle_pending|=32;
        physics[cell]=bottle_gate==2?(world_room==BOTTLE_NORTH_ROOM?0x7c+index:world_room==BOTTLE_WEST_ROOM?0x7c+index:0x7e +index):1;
        index+=bottle_gate==2?6:4;
    }
    PatchObject(cell,BOTTLE_PATCH+(u16)index*132);
}
static void BottleSpark(Actor *e){
    BottleSparkMove(e);
    Actor *a=actors;
    if(!jump_time && abs((s16)a->x-BottleCoordinate(e->x))<12 && abs((s16)a->y-BottleCoordinate(e->y))<12 && !invincible){
        if(a->hp)--a->hp;invincible=60;Sfx(SFX_HURT);OpeningHud();
    }
}
