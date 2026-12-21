/* Hardhat Beetle movement, in the original 1/16-pixel entity coordinates.
 * Background collision runs after movement and before the four-field steering.
 * Combat/recoil and falling are supplied by the room's entity scheduler. */
#ifdef BEETLE_BACKGROUND
typedef struct {u8 x,y,xf,yf; s8 vx,vy;u8 variant;} BottleBeetleMotion;
static s8 BottleBeetleSteer(s8 current,s8 target){
    u8 delta=(u8)target-(u8)current;
    return !delta?current:(s8)((u8)current+(delta&128?-1:1));
}
static void BottleBeetleStep(BottleBeetleMotion *e,u8 px,u8 py,u8 frame,u8 index){
    StalfosCoordinate(&e->x,&e->xf,e->vx);StalfosCoordinate(&e->y,&e->yf,e->vy);
    u8 contact=BEETLE_BACKGROUND(e);e->variant=(frame>>3)&1;
    if((frame^index)&3)return;
    s8 vx,vy;StalfosVector((s8)(px-e->x),(s8)(py-e->y),(BEETLE_RANDOM()^index)%8+4,&vx,&vy);
    e->vy=BottleBeetleSteer(e->vy,vy);if(contact&12)e->vy=0;
    e->vx=BottleBeetleSteer(e->vx,vx);if(contact&3)e->vx=0;
}
#endif
