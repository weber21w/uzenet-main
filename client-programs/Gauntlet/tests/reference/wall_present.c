/* Original NES $adac/$adc9 wall-neighbor classification. */
static u8 WallPresentReference(u8 x,u8 y){
    u8 bits,flags;x&=62;y&=62;
    Read(LEVEL_NES_RAM+0xc6,&flags,1);
    if(!(flags&128)){
        Read(LEVEL_NES_RAM+0x300+(u16)(y>>1)*4+(x>>4),&bits,1);
        if(bits&(GameBit((x>>1)&7)))return 1;
    }
    u8 object,kind;Read(LEVEL_INTERACTION+(u16)y*64+x,&object,1);
    if(!object)return 0;
    Read(LEVEL_OBJECT_KIND+object-1,&kind,1);
    return kind==4||kind==5||(kind>=7&&kind<=9);
}
