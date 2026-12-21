/* NES $b1dd..$b284: three reflections, collision-sector and corner tables. */
static u8 BounceSolid(u8 x,u8 y){
    u8 object=ContactAt(x,y,0),kind=object?NesRead(0x400+object-1):TerrainAt(x>>2,y>>2)?2:0;
    static const u8 solid[10] PROGMEM={204,99,0,2,0,192,21,16,0,9};
    return kind<76&&!!(pgm_read_byte(solid+(kind>>3))&GameBit(kind&7));
}
static void __attribute__((used,noinline)) Ricochet(Shot *s,u8 shot,u8 x,u8 y){
    u8 count=LobRead(0x1d+shot)+1;
    if(count>=4){LobWrite(0x1d+shot,0);s->life=0;return;}
    LobWrite(0x1d+shot,count);
    u8 rx=(u8)((s->x+2)>>1)-x,ry=(u8)((s->y+2)>>1)-y;
    u8 sector=(rx<3?0:rx<6?3:6)+(ry<3?0:ry<6?1:2);
    u8 side=SpiRamReadU8(1,(u16)SPECIAL_BANK+1344+sector);
    if(side!=8&&(side&1)){
        u8 mask=0;
        for(u8 n=0;n<4;++n){
            u16 a=(u16)SPECIAL_BANK+1353+(side/2)*8+n*2;
            s8 dx=SpiRamReadU8(1,a),dy=SpiRamReadU8(1,a+1);
            mask=(mask<<1)|(dx==-1?1:BounceSolid(x+dx,y+dy));
        }
        side=SpiRamReadU8(1,(u16)SPECIAL_BANK+1385+mask);
    }
    if(side!=8)side=SpiRamReadU8(1,(u16)SPECIAL_BANK+1401+s->direction*8+side);
    if(side==8)s->life=0;else s->direction=side;
}

