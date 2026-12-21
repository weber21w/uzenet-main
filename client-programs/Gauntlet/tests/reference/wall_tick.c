/* Original queued wall joining, backing updates and visible stamp. */
static u8 LevelWallTickReference(void){
    u8 q[3];Read(WALL_QUEUE,q,3);if(!q[2])return 0;
    u8 x,y;
    for(;;){
        if(!q[2]){Write(WALL_QUEUE,q,3);return 0;}
        u8 i=--q[2];x=(q[0]+pgm_read_byte(wall_dx+i))&63;y=q[1]+pgm_read_byte(wall_dy+i);
        if(WallPresent(x,y))break;
    }
    Write(WALL_QUEUE,q,3);
    if(y>=60)return 1;
    u8 mask=0;
    for(u8 n=0;n<8;++n)if(WallPresent(x+pgm_read_byte(wall_dx+n),y+pgm_read_byte(wall_dy+n)))mask|=128>>n;
    u8 index=pgm_read_byte(wall_shape+pgm_read_byte(wall_shape_rows+(mask>>3))+(mask&7)),object,kind=0,refs[4],pal[4];
    u16 cell=(u16)y*64+x;Read(LEVEL_INTERACTION+cell,&object,1);
    if(object)Read(LEVEL_OBJECT_KIND+object-1,&kind,1);
    if(kind==5)index+=47;
    Read(LEVEL_WALL_ART+(u16)index*4,refs,4);
    for(u8 r=0;r<2;++r){
        Read(LEVEL_BASE_ATTR+cell+r*64,pal+r*2,2);
        Write(LEVEL_BASE_MAP+cell+r*64,refs+r*2,2);
    }
    Stamp(x,y,refs,pal,15);return 1;
}
