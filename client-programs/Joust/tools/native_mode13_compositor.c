/* Protected spawn colors are local to the admitted sprite. Recolor only its
 * opaque source pixels, so shared platform/HUD palette entries never flash. */
static const u8 JoustSpawnTints[4] __attribute__((section(".joust_bg_tail"),used))={0,12,3,13};
static void JoustTintCell(const u8 *src,u8 dx,u8 dy,u8 flip,const u8 slots[4],u8 color){
 for(u8 y=0;y<8;y++)for(u8 x=0;x<8;x++){
  u8 sx=flip?7-x:x,pair=pgm_read_byte(src+(u16)y*4+(sx>>1));
  u8 ink=(sx&1)?pair>>4:pair&15;
  if(ink==15)continue;
  u8 xx=x+dx,yy=y+dy,tile=slots[(xx>>3)|((yy>>3)<<1)];
  if(tile==255)continue;
  u8 *out=ram_tiles+(u16)tile*32+(yy&7)*4+((xx&7)>>1);
  pair=pgm_read_byte(PaletteExtendedToStandardTable+*out);
  /* Zero selects a background underlay: foreground scenery wins. Nonzero
   * colours retain the existing uniform protected-spawn tint operation. */
  if(!color && ((xx&1)?pair>>4:pair&15))continue;
  ink=color?color:ink;
  pair=xx&1?(pair&15)|(ink<<4):(pair&240)|ink;
  *out=pgm_read_byte(PaletteStandardToExtendedTable+pair);
 }
}
/* One setup per source cell, shared by all destination quadrants/rows. */
void ProcessSprites(void){
    extern u8 joust_native_cell_count;
    extern volatile u8 joust_native_blit_count;
    extern const u8 *const JoustNativeCoverage[] PROGMEM;
    joust_native_blit_count=0;
    for(i=0;i<joust_native_cell_count;i++){
        u8 flags=sprites[i].flags, sx=sprites[i].x, sy=sprites[i].y;
        u8 dx=sx&7,dy=sy&7,slots[4],fresh=0;
        u16 cell=(u16)(sy>>3)*VRAM_TILES_H+(sx>>3);
        if(sx>=248)cell-=32;
        for(u8 q=0;q<4;q++){
            slots[q]=255;
            if(!(flags&(4u<<q)))continue;
            u16 pos=cell+(q&1)+((q&2)?VRAM_TILES_H:0);
            u8 tile=vram[pos];
            if(tile>=128){
                if(free_tile_index>=RAM_TILES_COUNT)continue;
                tile=free_tile_index++;
                CopyTileToRam(vram[pos]-128,tile);
                fresh|=1u<<q;
            }
            slots[q]=tile;joust_native_blit_count++;
        }
        u8 tileIndex=sprites[i].tileIndex&63;
        const u8 *src=(const u8 *)sprites_tile_banks[flags>>6]+(u16)tileIndex*32;
        const u8 *masks=(const u8 *)pgm_read_word(&JoustNativeCoverage[flags>>6])+(u16)tileIndex*8;
        u8 flip=flags&SPRITE_FLIP_X;
        if(flags&2)JoustTintCell(src,dx,dy,flip,slots,pgm_read_byte(JoustSpawnTints+(sprites[i].tileIndex>>6)));
        else {
        for(u8 row=0;row<8;row++){
            if(!pgm_read_byte(masks+row))continue;
            u8 yy=row+dy,q=yy>=8?2:0;
            const u8 *in=src+(u16)row*4;
            u8 offset=(yy&7)*4;
            if(slots[q]!=255){
                u8 *out=&ram_tiles[(u16)slots[q]*32+offset+(dx>>1)];
                if(flip)JoustBlitSpan(in+3,out,(9-dx)>>1,dx&1,0,1,dx&1);
                else JoustBlitSpan(in,out,(9-dx)>>1,dx&1,0,0,dx&1);
            }
            if(slots[q+1]!=255){
                u8 *out=&ram_tiles[(u16)slots[q+1]*32+offset];
                if(flip)JoustBlitSpan(in+((dx-1)>>1),out,(dx+1)>>1,0,dx&1,1,dx&1);
                else JoustBlitSpan(in+((8-dx)>>1),out,(dx+1)>>1,0,dx&1,0,dx&1);
            }
        }
        }
        for(u8 q=0;q<4;q++)if(fresh&(1u<<q))vram[(u16)(cell+(q&1)+((q&2)?VRAM_TILES_H:0))]=slots[q];
    }
}
