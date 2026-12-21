/* Original phase-aware stamping, seam recursion and row writes. */
static void StampReference(u8 x,u8 y,const u8 *refs,const u8 *pal,u8 mask){
    /* A seam-straddling actor's right column belongs at world column zero. */
    if(x==63&&(mask&10)){StampReference(0,y,refs+1,pal+1,(mask&10)>>1);mask&=5;}
    u8 *tiles=s240_pair_lut;
    for(u8 i=0,bit=1;i<4;++i,bit<<=1){
        if(!(mask&bit))continue;
        u8 *tile=tiles+i*16;
        if((mask&(bit>>1))&&refs[i]==refs[i-1]&&!((pal[i]^pal[i-1])&4))memcpy(tile,tile-16,16);
        else {
            ReadTile(refs[i],tile,bg_encode,pal[i]&4);
        }
        Descriptor(x+(i&1),y+(i>>1),pal[i]);
    }
    for(u8 row=0;row<2;++row,mask>>=2){
        u8 bits=mask&3;if(!bits)continue;
        u8 left=bits==2,count=bits==3?2:1,column=x+left;
        u16 cell=(u16)(y+row)*64+column;
        Write(LEVEL_MAP+cell,(void *)(refs+row*2+left),count);
        Write(LEVEL_ATTR+cell,(void *)(pal+row*2+left),count);
        u32 address=LEVEL_PANORAMA+(u16)(y+row)*8*LEVEL_STRIDE+(u16)column*2;
        u8 mirror=0;
        if(column<3){mirror=count;if(column+mirror>3)--mirror;}
        StampRows(address,tiles+row*32+left*16,count*2,mirror*2);
        monster_tiles+=count;
    }
}
