/* Source sword rectangles use sums of half-extents and signed8bit wrapped
 * distances. The Moblin's extended sword clashes before its body is tested.
 * Returns0=miss,1=clash,2=body hit. Box=(enabled,dx,rx,dy,ry), in GB direction. */
static u8 BottleMoblinRect(u8 ax,u8 ay,u8 rx,u8 ry,u8 bx,u8 by,u8 sx,u8 sy){
    s8 dx=ax-bx,dy=ay-by;
    return (dx<0?-(s16)dx:dx)<rx+sx && (dy<0?-(s16)dy:dy)<ry+sy;
}
static u8 BottleMoblinSwordContact(BottleMoblinMotion *e,u8 px,u8 py,u8 dir,const u8 *box,const u8 *weapon){
    if(!box[0] || !(u8)(px+8+box[1]))return 0;
    u8 x=px+box[1],y=py+box[3];
    if(dir!=e->dir && BottleMoblinRect(x,y,box[2],box[4],e->x+weapon[0],e->y+weapon[2],weapon[1],weapon[3]))return 1;
    return BottleMoblinRect(x,y,box[2],box[4],e->x+8,e->y+8,5,5)?2:0;
}
