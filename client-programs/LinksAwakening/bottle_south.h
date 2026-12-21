/* Southern room38: original dungeon Sword Moblin, crystal and key chest.
 * Only transient motion lives in SPI1:FCC; inventory remains per file. */
static u8 BottleMoblinContact(void *motion,u8 recoil);
#define MOBLIN_BACKGROUND(e) BottleMoblinContact(e,0)
#include "bottle_moblin_ai.h"
#include "bottle_moblin_combat.h"
static u8 BottleMoblinContact(void *motion,u8 recoil){
    BottleMoblinMotion *e=motion;
    BottleBeetleMotion m={e->x,e->y,e->xf,e->yf,e->vx,e->vy,0};u8 fall;
    u8 mask=BottleBeetleCollision(&m,actors[1].x,actors[1].y,recoil,&fall);
    e->x=m.x;e->y=m.y;
    if(fall){actors[1].hp=0;actors[1].stun=DROP_POOF;actors[1].frame=16;Sfx(SFX_SPLASH);}
    return mask;
}
static void BottleSouthLoad(void){
    if(interior!=241 || world_room!=BOTTLE_SOUTH_ROOM)return;
    BottleMoblinMotion m={32,96,0,0,0,0,0,0,0,2,1,0,0};
    SpiRamWriteFrom(1,BOTTLE_WEST_MOTION,(u8*)&m+2,11);
    actors[1].hp=(bottle_clear_mask&1)?0:2;actors[1].dir=actors[1].frame=0;actors[2].hp=255;
    if(!actors[1].hp)actors[1].stun=0;
    if(BottleStatus(world_room)&16){bottle_chest_pending=1;physics[43]=0x60;}
}
static u8 BottleSouthSwordBox(u8 *box){
    if(!attack || jump_time)return 0;
    u8 dir=actors[0].dir^3,phase=attack>11?0:attack>8?1:2;
    SpiRamReadInto(0,BOTTLE_SOUTH_SWORD_BOXES+(dir*3+phase)*5,box,5);
    return box[0] && (u8)(actors[0].x+8+box[1]);
}
static void BottleSouthCrystal(Actor *e,u8 oldx,u8 oldy){
    if(e->frame)--e->frame;
    if(Near(actors[0].x,actors[0].y,e->x,e->y,12)){actors[0].x=oldx;actors[0].y=oldy;}
    u8 box[5];
    if(BottleSouthSwordBox(box) && BottleSwitchStart(&bottle_switch_stage,&e->frame,
       BottleMoblinRect(actors[0].x+box[1],actors[0].y+box[3],box[2],box[4],e->x+8,e->y+8,5,5)))Sfx(SFX_SWITCH);
}
static void BottleSouthMoblin(Actor *e){
    BottleMoblinMotion m;m.x=e->x;m.y=e->y;
    SpiRamReadInto(1,BOTTLE_WEST_MOTION,(u8*)&m+2,11);
    if(m.timer)--m.timer;if(m.private_timer)--m.private_timer;
    if(e->frame){
        BottleMoblinAlert(&m,actors[0].x,actors[0].y,1);
        --e->frame;s8 vx=m.vx,vy=m.vy;
        SpiRamReadInto(1,BOTTLE_WEST_MOTION+11,(u8*)&m.vx,2);
        StalfosCoordinate(&m.x,&m.xf,m.vx);StalfosCoordinate(&m.y,&m.yf,m.vy);
        BottleMoblinContact(&m,1);m.vx=vx;m.vy=vy;
    }else{
        u8 hit=0;
        if(attack && !jump_time){
            u8 boxes[9],dir=actors[0].dir^3;
            BottleSouthSwordBox(boxes);
            SpiRamReadInto(0,BOTTLE_SOUTH_WEAPON_BOXES+m.variant*4,boxes+5,4);
            hit=BottleMoblinSwordContact(&m,actors[0].x,actors[0].y,dir,boxes,boxes+5);
        }
        if(hit){
            s8 rx,ry;StalfosVector((s8)(m.x-actors[0].x),(s8)(m.y-actors[0].y),hit==1?24:48,&rx,&ry);
            sprite[0]=rx;sprite[1]=ry;SpiRamWriteFrom(1,BOTTLE_WEST_MOTION+11,sprite,2);
            e->frame=hit==1?8:10;
            if(hit==1){BottleMoblinAlert(&m,actors[0].x,actors[0].y,1);Sfx(SFX_POKE);}
            else{
                --e->hp;Sfx(SFX_HIT);
                if(!e->hp){BottleHistoryDefeat(0);e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;e->frame=16;return;}
            }
        }else{
            BottleMoblinStep(&m,actors[0].x,actors[0].y,opening_tick,0,0);
            BottleWestDamage(e,1);
        }
    }
    e->x=m.x;e->y=m.y;e->dir=m.variant;
    SpiRamWriteFrom(1,BOTTLE_WEST_MOTION,(u8*)&m+2,11);
}
static void BottleSouthDraw(Actor *e){
    if(e->stun==102){Draw(e->x,e->y,224+BOTTLE_SOUTH_SWITCH_FRAME);return;}
    u8 parts[13];SpiRamReadInto(0,BOTTLE_SOUTH_POSES+e->dir*13,parts,13);
    for(u8 i=0;i<parts[0];++i){
        s16 x=(s16)e->x+(s8)parts[1+i*3],y=(s16)e->y+(s8)parts[2+i*3];
        Draw((u8)x,(u8)y,224+parts[3+i*3]);
    }
}
static u8 BottleSouthPaint(void){
    if(interior!=241 || world_room!=BOTTLE_SOUTH_ROOM || !bottle_chest_pending)return 0;
    bottle_chest_pending=0;PatchObject(43,21527U);physics[43]=0x60;return 1;
}
static u8 BottleSouthInteract(u16 pressed){
    Actor *a=actors;
    if(exploration || interior!=241 || world_room!=BOTTLE_SOUTH_ROOM || !(pressed&BTN_A) ||
       a->dir!=1 || jump_time || !Near(a->x,a->y,48,80,10))return 0;
    if(BottleStatus(world_room)&16)return 1;
    BottleStatusSet(world_room,16);bottle_chest_pending=1;bottle_beak_hold=1;attack=0;
    u16 at=BOTTLE_KEYS+selection;SpiRamWriteU8(1,at,SpiRamReadU8(1,at)+1);
    ScrollWait(1);OpeningRender();MusicEvent(0x10);OpenDialogue(31);return 1;
}
static void BottleSouthHeld(void){
    if(interior==241 && world_room==BOTTLE_SOUTH_ROOM && bottle_beak_hold && dialogue)
        Draw(actors[0].x,actors[0].y-16,224+BOTTLE_SOUTH_KEY_FRAME);
}
