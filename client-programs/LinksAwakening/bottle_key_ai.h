/* Source key drop: fractional gravity, floor bounce, and the small-bounce stop.
 * XY speed is zero for the Bottle room's event drop. */
static u8 BottleKeyFall(u8 *z,u8 *fraction,s8 *speed){
    StalfosCoordinate(z,fraction,*speed);*speed-=2;
    if(!(*z&128))return 0;
    *z=0;u8 bounce=~(*speed>>1);
    *speed=bounce>=7?bounce:0;return bounce>=7;
}
