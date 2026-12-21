/* Spike Traps use source collision-box 2, not Link's footprint or box 0.
 * The room port supplies the physics/fine-collision lookup macros. */
static u8 BottleTrapWall(s16 x,s16 y){
    if(x<0 || x>=160 || y<0 || y>=128)return 1;
    u8 f=TRAP_PHYSICS(x,y);
    if(f>=0x7c && f<0x8e){if(f<0x80)f+=4;return TRAP_FINE(f,x,y);}
    return f==1 || f==3 || f==4 || (f>=0x10 && f<0xa0) || (f>=0xd0 && f<0xd4) || f==255;
}
static u8 BottleTrapCollision(BottleTrapMotion *e){
    u8 mask=0;
    if(e->vx && BottleTrapWall((s16)e->x+(e->vx<0?-1:16),(s16)e->y+8))mask=e->vx<0?2:1;
    if(e->vy && BottleTrapWall((s16)e->x+8,(s16)e->y+(e->vy<0?-1:16)))mask|=e->vy<0?4:8;
    return mask;
}
