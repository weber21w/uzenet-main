/* Source 19:47F0 mirror motion. Input uses the original GB direction bits;
 * collision and combat are supplied separately by the room. */
#ifndef BOTTLE_MIMIC_MOTION_DEFINED
#define BOTTLE_MIMIC_MOTION_DEFINED
typedef struct {u8 x,y,xf,yf; s8 vx,vy; u8 dir,inertia,variant;} BottleMimicMotion;
#endif
static void BottleMimicStep(BottleMimicMotion *e,u8 held,u8 linkdir){
    if(!(held&15))return;
    u8 x=held&3,y=(held>>2)&3;
    e->vx=x==1?-12:x==2?12:0;
    e->vy=y==1?12:y==2?-12:y==3?-16:0;
    StalfosCoordinate(&e->x,&e->xf,e->vx);
    StalfosCoordinate(&e->y,&e->yf,e->vy);
    MIMIC_BACKGROUND(e);
    e->dir=linkdir^1;++e->inertia;
    e->variant=(e->dir<<1)|((e->inertia>>4)&1);
}

/* The original removes the sword-clink flag only when its back faces Link.
 * Differences are signed eight-bit values; equal magnitudes choose Y. */
static u8 BottleMimicVulnerable(BottleMimicMotion *e,u8 px,u8 py){
    s8 dx=px-e->x,dy=py-e->y;
    u8 ax=dx<0?-(s16)dx:dx,ay=dy<0?-(s16)dy:dy;
    u8 toward=ax>ay?(dx<0?1:0):(dy<0?2:3);
    return (e->dir^1)==toward;
}
