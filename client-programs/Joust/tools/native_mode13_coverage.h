/* Source-row opacity masks avoid reserving or copying transparent quadrants. */
#ifdef __AVR__
u8 JoustCoverageMask(const u8 *rows,u8 dx,u8 dy,u8 flip,const u8 *opacity);
#else
static u8 JoustCoverageMask(const u8 *masks,u8 dx,u8 dy,u8 flip){
    u8 bits=0,left=flip?(u8)(255u<<dx):(u8)(255u>>dx);
    for(u8 row=0;row<8;row++){
        u8 q=(row+dy>=8)?2:0,mask=pgm_read_byte(masks+row);
        if(mask&left)bits|=4u<<q;
        if(dx && (mask&(u8)~left))bits|=8u<<q;
    }
    return bits;
}
#endif
