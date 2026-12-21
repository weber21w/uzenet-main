/* Original floating-item bob, minimum jump height and hitbox38 geometry. */
static u8 BottleFloatingBob(u8 frame){
    u8 i=(frame>>3)&7;return i<2 || i==7?15:i==2 || i==6?16:17;
}
static u8 BottleFloatingNear(u8 ex,u8 ey,u8 z,u8 px,u8 py,u8 jump){
    s8 dx=ex-px,dy=ey-py+4-z;
    return jump>=12 && (dx<0?-(s16)dx:dx)<11 && (dy<0?-(s16)dy:dy)<12;
}
/* The original generic entity renderer multiplexes airborne shadows by
 * frame parity and actual entity index. Staged for the next native build. */
static u8 BottleFloatingShadow(u8 frame,u8 index){return !((frame^index)&1);}
