/* Source Spike Trap state machine, staged for the first west locked room.
 * Collision reports contact without rolling position back (NoBGCollision=1).
 * The entity scheduler decrements timer before calling this routine. */
#ifdef SPIKE_COLLISION
typedef struct __attribute__((may_alias)) {u8 x,y,xf,yf; s8 vx,vy;u8 state,timer,dir,home_x,home_y;} BottleTrapMotion;
static u8 BottleTrapStep(BottleTrapMotion *e,u8 px,u8 py){
    if(!e->state){e->home_x=e->x;e->home_y=e->y;e->state=1;return 0;}
    if(e->state==1){
        if(e->timer)return 0;
        e->vx=e->vy=0;s8 dx=px-e->x,dy=py-e->y;
        if((u8)(dy+18)<36){e->dir=dx<0?1:0;e->vx=dx<0?-32:32;e->timer=24;}
        else if((u8)(dx+18)<36){e->dir=dy<0?2:3;e->vy=dy<0?-32:32;e->timer=16;}
        else return 0;
        if(SPIKE_COLLISION(e)){e->timer=0;return 0;}
        e->state=2;return 1;
    }
    if(e->state==2){
        StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
        if(e->timer && !SPIKE_COLLISION(e))return 0;
        e->state=3;e->timer=32;return 2;
    }
    if(e->timer)return 0;
    e->vx=e->dir==0?-8:e->dir==1?8:0;e->vy=e->dir==2?8:e->dir==3?-8:0;
    StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
    if(e->x==e->home_x && e->y==e->home_y){e->timer=32;e->state=1;}
    return 0;
}
#endif
