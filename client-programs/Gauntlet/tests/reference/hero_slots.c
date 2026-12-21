/* Preserved C destination-preparation loop from PlayerSpritesDraw.
 * Test fixture supplies types, cache globals and SpriteBackground. */
static void HeroSlotsReference(u16 px,u16 py,u8 height,u8 *slots){
    memset(slots,255,height==24?12:9);
    u8 left=px>>3,top=py>>3;
    for(u8 yy=top;yy<=(py+height-1)>>3;++yy){
        if(yy<=cached_y||yy>=cached_y+25)continue;
        for(u8 xx=left;xx<=(px+15)>>3;++xx){
            u8 column=(xx-cached_x)&63;if(column>=31)continue;
            if(!(reference_mask&((u16)1<<((yy-top)*3+xx-left))))continue;
            u8 *maprow=(u8 *)pgm_read_word(s240_map_rows+yy-cached_y);
            if(maprow[column]>=96){slots[(yy-top)*3+xx-left]=(maprow[column]-96)>>2;continue;}
            if(sprite_count>=26)continue;
            slots[(yy-top)*3+xx-left]=SpriteBackground(xx,yy,maprow[column]-((u16)s240_lut>>8));
        }
    }
}
