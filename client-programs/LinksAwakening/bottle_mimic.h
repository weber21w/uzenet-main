/* Room34's two green Masked Mimics. Fractions and recoil share the transient
 * per-room motion area, not the per-file inventory or event flags. */
#define BOTTLE_MIMIC_MOTION_DEFINED
typedef struct {u8 x,y,xf,yf; s8 vx,vy; u8 dir,inertia,variant;} BottleMimicMotion;
static u8 BottleMimicContact(void *motion,u8 recoil){
    BottleMimicMotion *e=motion;
    BottleBeetleMotion m={e->x,e->y,e->xf,e->yf,e->vx,e->vy,0};u8 fall;
    u8 mask=BottleBeetleCollision(&m,actors[bottle_index+1].x,actors[bottle_index+1].y,recoil,&fall);
    e->x=m.x;e->y=m.y;
    if(fall){Actor *a=actors+bottle_index+1;a->hp=0;a->stun=DROP_POOF;a->frame=16;Sfx(SFX_SPLASH);}
    return mask;
}
#define MIMIC_BACKGROUND(e) BottleMimicContact(e,0)
#include "bottle_mimic_ai.h"
static void BottleMimicLoad(void){
    if(interior!=241 || world_room!=BOTTLE_MIMIC_ROOM)return;
    memset(sprite,0,14);SpiRamWriteFrom(1,BOTTLE_WEST_MOTION,sprite,14);
    for(u8 i=1;i<3;++i){actors[i].hp=(bottle_clear_mask&(1<<(i-1)))?0:2;actors[i].dir=actors[i].frame=0;if(!actors[i].hp)actors[i].stun=0;}
    actors[3].frame=0;if(bottle_clear_mask&4)actors[3].hp=actors[3].stun=0;
}
static void BottleMimicActor(Actor *e,u8 i){
    if(e->stun==46){
        if(!physics[(e->y>>4)*10+(e->x>>4)])e->frame=1;
        if(e->frame && CollectNear(e)){
            if(wallets[selection]<999)++wallets[selection];e->hp=e->stun=0;BottleHistoryDefeat(i);Sfx(SFX_RUPEE);OpeningHud();
        }
        return;
    }
    BottleMimicMotion *m=(BottleMimicMotion*)(void*)sprite;u16 at=BOTTLE_WEST_MOTION+i*7;bottle_index=i;
    m->x=e->x;m->y=e->y;SpiRamReadInto(1,at,sprite+2,4);
    m->dir=e->dir>>1;m->inertia=SpiRamReadU8(1,at+4);m->variant=e->dir;
    if(e->frame){
        --e->frame;s8 vx=m->vx,vy=m->vy;SpiRamReadInto(1,at+5,sprite+4,2);
        StalfosCoordinate(&m->x,&m->xf,m->vx);StalfosCoordinate(&m->y,&m->yf,m->vy);
        BottleMimicContact(m,1);m->vx=vx;m->vy=vy;
    }else{
        u8 x,y;Sword(&x,&y);
        if(attack==14 && Near(x,y,e->x,e->y,13)){
            if(BottleMimicVulnerable(m,actors[0].x,actors[0].y)){
                --e->hp;e->frame=16;Sfx(SFX_HIT);
                if(!e->hp){BottleHistoryDefeat(i);e->dir=DropChoice(e->x,e->y);e->stun=DROP_POOF;return;}
                StalfosVector((s8)(e->x-actors[0].x),(s8)(e->y-actors[0].y),48,(s8*)(sprite+16),(s8*)(sprite+17));
                SpiRamWriteFrom(1,at+5,sprite+16,2);
            }else Sfx(SFX_POKE);
            return;
        }
        u16 keys=previous_buttons;
        u8 held=!!(keys&BTN_RIGHT)|(!!(keys&BTN_LEFT)<<1)|(!!(keys&BTN_UP)<<2)|(!!(keys&BTN_DOWN)<<3);
        BottleMimicStep(m,held,actors[0].dir^3);e->dir=m->variant;
        BottleWestDamage(e,1);
    }
    e->x=m->x;e->y=m->y;SpiRamWriteFrom(1,at,sprite+2,4);SpiRamWriteU8(1,at+4,m->inertia);
}
static void BottleMimicDraw(Actor *e){
    if(e->stun==46){if(e->frame)Draw(e->x,e->y,233);return;}
    Draw(e->x,e->y,224+e->dir+(e->dir>=6));
}
