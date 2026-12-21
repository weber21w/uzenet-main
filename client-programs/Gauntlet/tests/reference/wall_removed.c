/* Original bitmap clear followed by raw redraw-queue coordinates. */
static void LevelWallRemovedReference(u8 x,u8 y){
    u32 a=LEVEL_NES_RAM+0x300+(u16)(y>>1)*4+(x>>4);u8 bits;
    Read(a,&bits,1);bits&=~(GameBit((x>>1)&7));Write(a,&bits,1);
    u8 queue[3]={x,y,8};Write(WALL_QUEUE,queue,3);
}
