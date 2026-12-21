/* Source box0 at +8,+8, five-pixel radii. Shield box is bank20:4B4A.
 * The source's zero-X sentinel suppresses a wrapped shield at X=0. */
static u8 BottleSpikedShield(BottleSpikedMotion *e,u8 px,u8 py,u8 dir){
    u8 dx=dir==0?16:dir==1?0:8,dy=dir==2?0:dir==3?13:8;
    return (u8)(px+8+dx) && BottleMoblinRect(px+dx,py+dy,dir<2?3:8,dir<2?8:dir==2?3:4,e->x+8,e->y+8-e->z,5,5);
}
static u8 BottleSpikedTouch(BottleSpikedMotion *e,u8 px,u8 py){
    return BottleMoblinRect(px,py,4,4,e->x,e->y-e->z,5,5);
}
