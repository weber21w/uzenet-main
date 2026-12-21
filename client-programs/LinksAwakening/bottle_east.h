/* Global per-file Bottle crystal state; local animation remains transient. */
#include "bottle_switch_ai.h"
static u8 bottle_switch_state,bottle_switch_stage,bottle_switch_pending,bottle_switch_count;
static void BottleSwitchPhysics(void){
    for(u8 i=0;i<bottle_switch_count;++i){
        u8 cell=SpiRamReadU8(0,BOTTLE_SWITCH_META+4+i*2),kind=SpiRamReadU8(0,BOTTLE_SWITCH_META+5+i*2);
        physics[cell]=(!!bottle_switch_state!=kind)?4:0;
    }
}
/* Patch the target backing image before scroll staging reads it. Updating
 * only after LoadOpening(4) would leave the scrolled framebuffer in state 0. */
static void BottleSwitchBacking(void){
    if(SpiRamReadU16(0,BOTTLE_SWITCH_META)!=0x5342 || !SpiRamReadU8(1,BOTTLE_SWITCH+selection))return;
    u8 count=SpiRamReadU8(0,BOTTLE_SWITCH_META+2);
    for(u8 i=0;i<count;++i){
        u8 cell=SpiRamReadU8(0,BOTTLE_SWITCH_META+4+i*2),kind=SpiRamReadU8(0,BOTTLE_SWITCH_META+5+i*2);
        u16 dst=(u16)(cell/10)*40+(cell%10)*2,src=BOTTLE_SWITCH_PATCH+(kind?3:2)*132U;
        for(u8 q=0;q<4;++q){
            u16 tile=dst+(q>>1)*20+(q&1);SpiRamReadInto(0,src+q*33,sprite,33);
            SpiRamWriteU8(0,ASSET_ATTRIBUTES+tile,sprite[0]);SpiRamWriteFrom(0,tile*32,sprite+1,32);
        }
    }
}
static void BottleSwitchLoad(void){
    bottle_switch_stage=bottle_switch_pending=bottle_switch_count=0;
    if(interior!=241)return;
    bottle_switch_state=SpiRamReadU8(1,BOTTLE_SWITCH+selection);
    if(SpiRamReadU16(0,BOTTLE_SWITCH_META)==0x5342)bottle_switch_count=SpiRamReadU8(0,BOTTLE_SWITCH_META+2);
    BottleSwitchPhysics();
    if(world_room==BOTTLE_EAST_ROOM){actors[1].hp=1;actors[2].hp=255;actors[3].hp=1;actors[3].dir=128;}
}
static void BottleSwitchFrame(void){
    if(interior!=241 || exploration || !bottle_switch_stage)return;
    u8 old=bottle_switch_state,mask=BottleSwitchStep(&bottle_switch_stage,&bottle_switch_state);
    if(old!=bottle_switch_state){SpiRamWriteU8(1,BOTTLE_SWITCH+selection,bottle_switch_state);BottleSwitchPhysics();}
    if(mask&1)bottle_switch_pending=1+(bottle_switch_stage==4?1:bottle_switch_state?2:0);
    if(mask&2)bottle_switch_pending=1+(bottle_switch_stage==6?4:bottle_switch_state?3:5);
}
static void BottleSwitchPaint(void){
    if(interior!=241 || !bottle_switch_pending)return;
    u8 patch=bottle_switch_pending-1;bottle_switch_pending=0;
    /* Every block of this class uses the same four source tiles. Fetch
     * them once, and allocate overwrite slots without reading the old BG.
     * Commit all blocks together so the source's nine-field timing is kept. */
    u8 pal[4],first=live_count;u16 src=BOTTLE_SWITCH_PATCH+(u16)patch*132;
    for(u8 q=0;q<4;++q){pal[q]=SpiRamReadU8(0,src+q*33);SpiRamReadInto(0,src+q*33+1,sprite+q*32,32);}
    for(u8 i=0;i<bottle_switch_count;++i){
        u8 kind=SpiRamReadU8(0,BOTTLE_SWITCH_META+5+i*2);
        if(kind!=(patch>=3))continue;
        u8 object=SpiRamReadU8(0,BOTTLE_SWITCH_META+4+i*2);
        u16 base=(u16)(object/10)*40+(object%10)*2;
        for(u8 q=0;q<4;++q){
            u16 cell=base+(q>>1)*20+(q&1);u8 attr=pal[q]|(attributes[cell]&128);
            if(attributes[cell]!=attr){attributes[cell]=attr;SpiRamWriteU8(0,ASSET_ATTRIBUTES+cell,attr);}
            SpiRamWriteFrom(0,cell*32,sprite+q*32,32);
            u8 slot=vram[cell];
            if(slot>=253){
                if(live_count==CAPACITY){HideoutFlushBatch(255);first=0;}
                slot=live_count++;cells[slot]=cell;
            }else slot&=127;
            vram[cell]=slot;memcpy(pixels[slot],sprite+q*32,32);
        }
    }
    if(live_count>live_peak)live_peak=live_count;Flush();
    while(live_count>first)vram[cells[--live_count]]=255;
}
static void BottleEastActor(Actor *e,u8 oldx,u8 oldy){
    if(e->frame)--e->frame;
    if(Near(actors[0].x,actors[0].y,e->x,e->y,12)){actors[0].x=oldx;actors[0].y=oldy;}
    if(e->stun==102 && attack==14){
        u8 x,y;Sword(&x,&y);
        if(BottleSwitchStart(&bottle_switch_stage,&e->frame,Near(x,y,e->x,e->y,13)))Sfx(SFX_SWITCH);
    }
}
static u8 BottleEastInteract(u16 pressed){
    Actor *a=actors,*e=actors+1;
    if(exploration || interior!=241 || world_room!=BOTTLE_EAST_ROOM || !(pressed&BTN_A) || jump_time ||
       abs((s16)a->x-e->x)>=16 || abs((s16)a->y-e->y)>=20 || !Facing(a,e))return 0;
    u16 src=BOTTLE_EAST_DIALOG+((BottleStatus(BOTTLE_NORTH_ROOM)&16)?160:0);
    attack=0;ScrollWait(1);SpiRamReadInto(0,src+128,sprite,32);SpiRamWriteFrom(1,ROOM_TEXT+128,sprite,32);
    SpiRamReadInto(0,src,sprite,128);OpenRoomDialogue();return 1;
}
