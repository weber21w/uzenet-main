/* Original sword Moblin bank7 states for ordinary dungeon maps (not the
 * Bow-Wow hideout). Scheduler decrements both countdowns before each call. */
typedef struct {u8 x,y,xf,yf;s8 vx,vy;u8 state,timer,private_timer,dir,inertia,variant,collision;} BottleMoblinMotion;
static u8 BottleMoblinDirection(BottleMoblinMotion *e,u8 px,u8 py){
    s8 dx=px-e->x,dy=py-e->y;
    u8 ax=dx<0?-(s16)dx:dx,ay=dy<0?-(s16)dy:dy;
    return ax>ay?(dx<0?1:0):(dy<0?2:3);
}
static void BottleMoblinVariant(BottleMoblinMotion *e){
    ++e->inertia;e->variant=((3-e->dir)<<1)|((e->inertia>>4)&1);
}
static void BottleMoblinReverse(BottleMoblinMotion *e){
    e->dir^=1;e->vx=e->dir==0?6:e->dir==1?-6:0;e->vy=e->dir==2?-6:e->dir==3?6:0;
}
static void BottleMoblinAlert(BottleMoblinMotion *e,u8 px,u8 py,u8 alarm){
    if(!alarm && ((u8)(px-e->x+48)>=96 || (u8)(py-e->y+48)>=96 || (BottleMoblinDirection(e,px,py)^1)==e->dir))return;
    if(e->state!=2)e->private_timer=16;
    e->state=2;e->timer=128;
}
static void BottleMoblinStep(BottleMoblinMotion *e,u8 px,u8 py,u8 frame,u8 index,u8 alarm){
    u8 state=e->state;
    if(!state){
        e->collision=MOBLIN_BACKGROUND(e);e->inertia=0;BottleMoblinAlert(e,px,py,alarm);
        if(!e->timer){e->timer=128;++e->state;BottleMoblinReverse(e);}return;
    }
    if(state==1){
        BottleMoblinAlert(e,px,py,alarm);if(e->collision)BottleMoblinReverse(e);
        StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
        e->collision=MOBLIN_BACKGROUND(e);BottleMoblinVariant(e);
        if(!e->timer){e->timer=48;e->state=0;}return;
    }
    if(!e->private_timer){
        if(!e->timer){e->timer=24;e->state=0;}
        BottleMoblinVariant(e);BottleMoblinVariant(e);
        StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
        e->collision=MOBLIN_BACKGROUND(e);
        if((frame^index)&15)return;
        StalfosVector((s8)(px-e->x),(s8)(py-e->y),10,&e->vx,&e->vy);
    }
    e->dir=BottleMoblinDirection(e,px,py);BottleMoblinVariant(e);
}
