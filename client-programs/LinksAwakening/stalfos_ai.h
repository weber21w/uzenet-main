/* Original infinity-norm targeting and 1/16-pixel entity arithmetic.
 * Staged for the Bottle Stalfos port; not included in the current ROM yet. */
static void StalfosVector(s8 dx,s8 dy,u8 speed,s8 *vx,s8 *vy){
    u8 x=dx<0?-(s16)dx:dx,y=dy<0?-(s16)dy:dy;
    u8 large=x>=y?x:y,small=x>=y?y:x,rem=0,minor=0;
    for(u8 n=speed;n;--n){rem+=small;if(rem>=large){rem-=large;++minor;}}
    u8 ax=x>=y?speed:minor,ay=x>=y?minor:speed;
    *vx=dx<0?-ax:ax;*vy=dy<0?-ay:ay;
}
static void StalfosCoordinate(u8 *position,u8 *fraction,s8 speed){
    s16 value=(s16)*fraction+(s16)speed*16;
    *position+=(s8)((u16)value>>8);*fraction=(u8)value;
}

/* Collision runs between XY movement and Z movement, as in the source.
 * Define this hook before including the staged state machine. The room port
 * supplies collision response; arithmetic-only users need no hook or state. */
#ifdef STALFOS_BACKGROUND
typedef struct {
    u8 x,y,xf,yf; s8 vx,vy;
    u8 z,zf; s8 vz;
    u8 state,timer,variant,private_timer,wander,ledge;
} StalfosMotion;
#ifdef STALFOS_PHYSICS
/* Bottle room 32: ordinary floor, walls, lowered switch blocks and quadrant-shaped doors.
 * Position rollback uses the field's starting position, not pixel snapping. */
static u8 StalfosWall(s16 x,s16 y,StalfosMotion *e,u8 frame){
    if(x<0 || x>=160 || y<0 || y>=128)return 1;
    u8 f=STALFOS_PHYSICS(x,y);
    if(f>=0xd0 && f<0xd4){
        if(f==0xd0){if(e->z){++e->ledge;return 0;}return 1;}
        if(e->ledge){if(frame&3)--e->ledge;return 0;}
        return 1;
    }
    if(f>=0x7c && f<0x8e){
        if(f<0x80)f+=4;
        return STALFOS_FINE(f,x,y);
    }
    /* The only physics-4 objects in this room are DB switch blocks. */
    if(f==4)return !!STALFOS_SWITCH_STATE();
    return f==1 || f==3 || (f>=0x10 && f<0xa0) || (f>=0xd0 && f<0xd4) || f==255;
}
static u8 StalfosBackground(StalfosMotion *e,u8 oldx,u8 oldy,u8 frame){
    u8 mask=0;if(!e->z || (e->z&128))e->ledge=0;
    if(e->vx && StalfosWall((s16)e->x+(e->vx<0?2:13),(s16)e->y+8,e,frame)){
        mask=e->vx<0?2:1;e->x=oldx;
    }
    if(e->vy && StalfosWall((s16)e->x+8,(s16)e->y+(e->vy<0?2:13),e,frame)){
        mask|=e->vy<0?4:8;e->y=oldy;
    }
    return mask;
}
#endif
static void StalfosAggressiveStep(StalfosMotion *e,u8 px,u8 py,u8 frame,u8 index){
    /* Countdown decrement belongs to the entity scheduler, before this call. */
    if(!e->state){if(!e->timer)e->state=1;return;}
    if(e->state==3){
        if(e->timer)return;
        StalfosCoordinate(&e->z,&e->zf,e->vz);
        if(e->z && !(e->z&128))return;
        e->z=0;e->vz=0;e->timer=32;e->state=0;return;
    }
    if(e->state==1){
        s8 dx=px-e->x,dy=py-e->y+e->z;
        if(!((frame^index)&3))StalfosVector(dx,dy,8,&e->vx,&e->vy);
        if((u8)(dx+28)<56 && (u8)(dy+28)<56){
            e->vz=40;StalfosVector(dx,dy,16,&e->vx,&e->vy);e->state=2;
        }
        StalfosCoordinate(&e->x,&e->xf,e->vx);
        StalfosCoordinate(&e->y,&e->yf,e->vy);
        STALFOS_BACKGROUND(e);
        e->variant=(frame>>2)&1;return;
    }
    StalfosCoordinate(&e->x,&e->xf,e->vx);
    StalfosCoordinate(&e->y,&e->yf,e->vy);
    STALFOS_BACKGROUND(e);
    StalfosCoordinate(&e->z,&e->zf,e->vz);
    e->vz-=2;
    if((u8)e->vz<2){e->vz=-64;e->timer=16;e->vx=e->vy=0;e->state=3;}
    e->variant=2;
}
#ifdef STALFOS_RANDOM
static void StalfosEvasiveStep(StalfosMotion *e,u8 px,u8 py,u8 frame,u8 held){
    /* Bottle Grotto has no thrown bones. The source still pauses for the
     * private countdown's final field before rejecting that later-dungeon AI. */
    if(e->private_timer==1)return;
    StalfosCoordinate(&e->x,&e->xf,e->vx);
    StalfosCoordinate(&e->y,&e->yf,e->vy);
    STALFOS_BACKGROUND(e);
    if(e->state){
        StalfosCoordinate(&e->z,&e->zf,e->vz);--e->vz;
        if(e->z&128){
            e->z=0;e->vz=0;e->vx=e->vy=8;e->state=0;e->private_timer=16;
        }
        return;
    }
    s8 dx=px-e->x,dy=py-e->y;
    if(held && (u8)(dx+36)<72 && (u8)(dy+36)<72){
        e->timer=8;e->private_timer=0;e->state=1;e->vz=21;
        StalfosVector(dx,dy,18,&e->vx,&e->vy);
        e->vx=-e->vx;e->vy=-e->vy;e->variant=2;return;
    }
    u8 collision=STALFOS_COLLISIONS(e);
    if(collision&3)e->vx^=0xf0;
    else if(collision&12)e->vy^=0xf0;
    if(e->wander || !(STALFOS_RANDOM()&0x2f)){
        u8 r=STALFOS_RANDOM()&3;e->vy=0;
        e->vx=r==0?0:r==1?6:-6;
        if(!e->vx)e->vy=(STALFOS_RANDOM()&1)?6:-6;
    }
    e->wander=0;e->variant=(frame>>3)&1;
}
#endif
#endif
