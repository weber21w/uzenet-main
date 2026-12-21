/* Original dungeon Spiked Beetle state handlers, bank7:7825..793C.
 * Movement/gravity and sword/shield interaction are separate caller phases.
 * Countdown is decremented by the entity scheduler before dispatch. */
typedef struct {u8 x,y;s8 vx,vy,vz;u8 state,timer,dir,variant,collision,hitbox,options,ignore,xf,yf,z,zf;} BottleSpikedMotion;
/* Original bank3:6F2A shield branch. A second shield contact does not
 * restart the flip, but still clears the generic enemy hit countdown. */
static void BottleSpikedFlip(BottleSpikedMotion *e,u8 dir){
    if(e->state!=3){
        e->state=3;e->vz=32;e->timer=255;
        e->vx=dir==0?16:dir==1?-16:0;e->vy=dir==2?-16:dir==3?16:0;
    }
    e->ignore=0;
}
static u8 BottleSpikedDirection(BottleSpikedMotion *e,u8 px,u8 py){
    s8 dx=px-e->x,dy=py-e->y;u8 ax=dx<0?-(s16)dx:dx,ay=dy<0?-(s16)dy:dy;
    return ax>ay?(dx<0?1:0):(dy<0?2:3);
}
static void BottleSpikedAligned(BottleSpikedMotion *e,u8 px,u8 py){
    e->hitbox=128;e->options=72;
    if((u8)(px-e->x+6)<10 || (u8)(py-e->y+6)<10){e->dir=BottleSpikedDirection(e,px,py);++e->state;e->timer=255;}
}
static void BottleSpikedDispatch(BottleSpikedMotion *e,u8 state,u8 px,u8 py,u8 frame){
    switch(state){
    case 0:
        e->vx=e->vy=0;
        if(!e->timer){
            e->timer=(SPIKED_RANDOM()&31)+48;++e->state;u8 dir;
            if(!(SPIKED_RANDOM()&6))dir=BottleSpikedDirection(e,px,py);else dir=SPIKED_RANDOM()&3;
            e->vx=dir==0?6:dir==1?-6:0;e->vy=dir==2?-6:dir==3?6:0;
        }
        BottleSpikedAligned(e,px,py);break;
    case 1:
        if(!e->timer){e->timer=24;e->state=0;}
        e->variant=(frame>>4)&1;BottleSpikedAligned(e,px,py);break;
    case 2:
        if(!e->timer)e->state=0;
        else{
            s8 vx=e->dir==0?24:e->dir==1?-24:0,vy=e->dir==2?-24:e->dir==3?24:0;
            if(vx!=e->vx)e->vx+=(s8)(vx-e->vx)<0?-1:1;
            if(vy!=e->vy)e->vy+=(s8)(vy-e->vy)<0?-1:1;
            if(e->collision)e->state=0;
        }
        e->variant=(frame>>4)&1;break;
    case 3:
        e->options=8;e->hitbox=0;e->variant=2+((frame>>4)&1);
        if(!e->timer){e->state=0;e->vz=24;e->vx=0;return;}
        if(e->timer<96)e->vx=e->timer&4?8:-8;
        {u8 ignore=e->ignore;e->ignore=1;e->collision=SPIKED_BACKGROUND(e);e->ignore=ignore;}
    }
}
static void BottleSpikedStep(BottleSpikedMotion *e,u8 px,u8 py,u8 frame){BottleSpikedDispatch(e,e->state,px,py,frame);}

/* Original per-field movement/gravity before state dispatch; recoil frames
 * are handled by the caller, which skips this phase as the source does. */
static void BottleSpikedBodyState(BottleSpikedMotion *e,u8 state){
    StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
    StalfosCoordinate(&e->z,&e->zf,e->vz);e->collision=SPIKED_BACKGROUND(e);e->vz-=2;
    if(!e->z || e->z&128){
        e->z=0;
        if(state==3){
            e->vx>>=1;e->vy>>=1;e->vz=~(e->vz>>1);
            if((u8)e->vz<7)e->vx=e->vy=e->vz=0;
        }else e->vz=0;
    }
}
static void BottleSpikedBody(BottleSpikedMotion *e){BottleSpikedBodyState(e,e->state);}
