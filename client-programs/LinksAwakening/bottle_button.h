/* Room39: source floor-button charge/reveal and floating magic powder. */
#include "bottle_button_ai.h"
#include "bottle_floating_ai.h"
static u8 bottle_button_charge,bottle_button_pressed,bottle_button_pending,bottle_reveal,bottle_reward_cell;
static u8 BottleButtonPatchIndex(void){return (bottle_reward_cell==38?2:0)+!!(BottleStatus(world_room)&16);}
static void BottleButtonLoad(void){
    bottle_button_charge=bottle_button_pressed=bottle_button_pending=bottle_reveal=bottle_reward_cell=0;
    if(interior!=241 || world_room!=BOTTLE_BUTTON_ROOM)return;
    actors[1].hp=255;
    for(u8 i=1;i<4;++i){actors[i+1].hp=(bottle_clear_mask&(1<<i))?0:1;actors[i+1].frame=0;}
    if(ToadstoolHeld())actors[4].hp=0;
    if(actors[4].hp)actors[4].dir=actors[4].frame=19;
    if(BottleStatus(world_room)&8){bottle_reward_cell=(BottleStatus(world_room)&32)?38:28;physics[bottle_reward_cell]=0x60;}
}
static void BottleButtonFrame(void){
    if(interior!=241 || world_room!=BOTTLE_BUTTON_ROOM || exploration || dialogue)return;
    if(bottle_reveal && !--bottle_reveal)bottle_button_pending|=4;
    if(bottle_reveal==4 && !(BottleStatus(world_room)&8)){
        bottle_reward_cell=(actors[0].y>=24 && actors[0].y<40 && actors[0].x>=112 && actors[0].x<144)?38:28;
        BottleStatusSet(world_room,8|(bottle_reward_cell==38?32:0));bottle_button_pending|=2;
    }
    if(jump_time)return;
    u8 cell=((actors[0].y+8)>>4)*10+((actors[0].x+8)>>4);
    u8 pressed=BottleButtonStep(&bottle_button_charge,&bottle_button_pressed,cell==58);
    if(pressed&1){bottle_button_pending|=1;Sfx(SFX_SWITCH);if(!(BottleStatus(world_room)&8)){bottle_reveal=15;Sfx(SFX_TREASURE);}}
}
static u8 BottleButtonPaint(void){
    if(interior!=241 || world_room!=BOTTLE_BUTTON_ROOM || !bottle_button_pending)return 0;
    if(bottle_button_pending&1){bottle_button_pending&=~1;PatchObject(58,16528U);}
    else if(bottle_button_pending&2){bottle_button_pending&=~2;PatchObject(bottle_reward_cell,16000U+(u16)BottleButtonPatchIndex()*132);physics[bottle_reward_cell]=0x60;}
    else bottle_button_pending=0;
    return 1;
}
static void BottleButtonActor(Actor *e,u8 i){
    if(e->stun==45){
        if(!physics[(e->y>>4)*10+(e->x>>4)])e->frame=1;
        if(e->frame && CollectNear(e)){
            actors[0].hp=actors[0].hp>MaxHealth()-2?MaxHealth():actors[0].hp+2;
            e->hp=e->stun=0;BottleHistoryDefeat(i);Sfx(SFX_HEART);OpeningHud();
        }
        return;
    }
    u8 z=BottleFloatingBob(opening_tick),t=jump_time&63;
    e->dir=e->frame;e->frame=z;
    if((jump_time&128) && BottleFloatingNear(e->x,e->y,z,actors[0].x,actors[0].y,BottleFeatherHeight(t))){
        u8 count=PowderCount();if(count<20)SpiRamWriteU8(1,POWDER_COUNTS+selection,count>10?20:count+10);
        SpiRamWriteU8(1,SHELL_FLAGS+selection,FieldFlags(selection)|48);
        e->hp=e->stun=0;BottleHistoryDefeat(i);Sfx(SFX_TREASURE);OpeningHud();
    }
}
static void BottleButtonDraw(Actor *e,u8 index){
    if(e->stun==102){Draw(e->x,e->y,224);return;}
    if(e->stun==45){if(e->frame)Draw(e->x,e->y,226);return;}
    if(BottleFloatingShadow(opening_tick,index))Draw(e->x+4,e->y+10,227);u8 parts[7];
    SpiRamReadInto(0,BOTTLE_BUTTON_POSES+((opening_tick>>3)&1)*7,parts,7);
    for(u8 i=0;i<parts[0];++i)Draw(e->x+(s8)parts[1+i*3],e->y-e->dir+(s8)parts[2+i*3],224+parts[3+i*3]);
}
static u8 BottleButtonInteract(u16 pressed){
    Actor *a=actors;
    if(exploration || interior!=241 || world_room!=BOTTLE_BUTTON_ROOM || !bottle_reward_cell || !(pressed&BTN_A) || jump_time ||
       a->dir!=1 || !Near(a->x,a->y,128,(bottle_reward_cell/10)*16+16,10))return 0;
    if(BottleStatus(world_room)&16)return 1;
    BottleStatusSet(world_room,16);bottle_button_pending|=2;bottle_beak_hold=1;attack=0;
    u16 at=BOTTLE_KEYS+selection;SpiRamWriteU8(1,at,SpiRamReadU8(1,at)+1);
    ScrollWait(1);OpeningRender();MusicEvent(0x10);OpenDialogue(31);return 1;
}
static void BottleButtonEffects(void){
    if(interior!=241 || world_room!=BOTTLE_BUTTON_ROOM)return;
    if(bottle_reveal)DrawEffect(128,32,ACTION_POOF+(bottle_reveal<=8));
    if(bottle_beak_hold && dialogue)Draw(actors[0].x,actors[0].y-16,225);
}
