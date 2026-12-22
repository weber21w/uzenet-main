#if defined(__AVR__) && !defined(JOUST_C_RENDER_REFERENCE)
/* The native dispatcher is now assembly; enforce its four-byte command ABI. */
typedef char JoustSpriteCommandLayout[(sizeof(struct SpriteStruct)==4 &&
    __builtin_offsetof(struct SpriteStruct,x)==0 &&
    __builtin_offsetof(struct SpriteStruct,y)==1 &&
    __builtin_offsetof(struct SpriteStruct,tileIndex)==2 &&
    __builtin_offsetof(struct SpriteStruct,flags)==3)?1:-1];
#else
/* Protected spawn colors are local to the admitted sprite. Recolor only its
 * opaque source pixels, so shared platform/HUD palette entries never flash. */
static const u8 JoustSpawnTints[4] PROGMEM __attribute__((used))={0,12,3,13};
#if !defined(__AVR__) || defined(JOUST_C_RENDER_REFERENCE)
static void JoustTintCell(const u8 *bank,const u8 *rows,u8 dx,u8 dy,u8 flip,const u8 slots[4],u8 color){
 for(u8 y=0;y<8;y++){
 const u8 *src=bank+(u16)pgm_read_byte(rows+y)*4;
 for(u8 x=0;x<8;x++){
  u8 sx=flip?7-x:x,pair=pgm_read_byte(src+(sx>>1));
  u8 ink=(sx&1)?pair>>4:pair&15;
  if(ink==15)continue;
  u8 xx=x+dx,yy=y+dy,tile=slots[(xx>>3)|((yy>>3)<<1)];
  if(tile==255)continue;
  u8 *out=ram_tiles+(u16)tile*32+(yy&7)*4+((xx&7)>>1);
  pair=pgm_read_byte(PaletteExtendedToStandardTable+*out);
  /* Zero selects a background underlay: foreground scenery wins. Nonzero
   * colours retain the existing uniform protected-spawn tint operation. */
  if((!color || (color&128)) && ((xx&1)?pair>>4:pair&15))continue;
  ink=(color&127)?(color&127):ink;
  pair=xx&1?(pair&15)|(ink<<4):(pair&240)|ink;
  *out=pgm_read_byte(PaletteStandardToExtendedTable+pair);
 }
 }
}
#else
extern void JoustTintCell(const u8 *,const u8 *,u8,u8,u8,const u8 *,u8);
#endif
/* One setup per source cell, shared by all destination quadrants/rows. */
/* Keep compositor temporaries out of main's permanent stack frame, which is
 * also present under the deeper gameplay and network call chains. */
void __attribute__((noinline)) ProcessSprites(void){
    extern u8 joust_native_cell_count;
    extern volatile u8 joust_native_blit_count;
    extern const u8 *const JoustNativeCoverage[] PROGMEM;
    extern const u8 *const JoustNativeRowMaps[] PROGMEM;
    extern const u8 *const JoustNativeVerticalBounds[] PROGMEM;
    extern u8 joust_native_tile_scratch[];
    joust_native_blit_count=0;
    for(i=0;i<joust_native_cell_count;i++){
        u8 flags=sprites[i].flags, sx=sprites[i].x, sy=sprites[i].y;
        /* Admission's bitmap is dead here; byte zero already holds i.
         * Borrow bytes 1..4 instead of four bytes on the compositor stack. */
        u8 *slots=joust_native_tile_scratch+1;
        u8 dx=sx&7,dy=sy&7,fresh=0;
        u16 cell=(u16)(sy>>3)*VRAM_TILES_H+(sx>>3);
        if(sx>=248)cell-=32;
        extern u8 JoustAcquireSpriteSlots(u16,u8,u8 *);
        fresh=JoustAcquireSpriteSlots(cell,flags,slots);
        u8 tileIndex=sprites[i].tileIndex&63;
#if defined(__AVR__) && !defined(JOUST_C_RENDER_REFERENCE)
        if(!(flags&2)){
            extern void JoustNormalCell(u8,u8,u8,u8,const u8 *);
            JoustNormalCell(flags,tileIndex,dx,dy,slots);
        }else{
#endif
        const u8 *src=(const u8 *)sprites_tile_banks[flags>>6];
        const u8 *rows=(const u8 *)pgm_read_word(&JoustNativeRowMaps[flags>>6])+(u16)tileIndex*8;
        const u8 *masks=(const u8 *)pgm_read_word(&JoustNativeCoverage[flags>>6]);
        u8 flip=flags&SPRITE_FLIP_X;
        if(flags&2){
            u8 color=pgm_read_byte(JoustSpawnTints+(sprites[i].tileIndex>>6));
            if((flags>>6)==1 && tileIndex>=JOUST_SPAWN_FEET_FIRST && tileIndex<JOUST_SPAWN_FEET_FIRST+3)color|=128;
            JoustTintCell(src,rows,dx,dy,flip,slots,color);
        }
        else {
        u8 extent=pgm_read_byte((const u8 *)pgm_read_word(&JoustNativeVerticalBounds[flags>>6])+tileIndex);
        u8 left=flip?(u8)(255u<<dx):(u8)(255u>>dx);
        for(u8 row=extent&7;!(extent&128) && row<=(extent>>3);row++){
            u8 mask=pgm_read_byte(masks+pgm_read_byte(rows+row));if(!mask)continue;
            u8 yy=row+dy,q=yy>=8?2:0;
            const u8 *in=src+(u16)pgm_read_byte(rows+row)*4;
            u8 offset=(yy&7)*4;
            if((mask&left) && slots[q]!=255){
                u8 *out=&ram_tiles[(u16)slots[q]*32+offset+(dx>>1)];
                if(flip)JoustBlitSpan(in+3,out,(9-dx)>>1,dx&1,0,1,dx&1);
                else JoustBlitSpan(in,out,(9-dx)>>1,dx&1,0,0,dx&1);
            }
            if((mask&(u8)~left) && slots[q+1]!=255){
                u8 *out=&ram_tiles[(u16)slots[q+1]*32+offset];
                if(flip)JoustBlitSpan(in+((dx-1)>>1),out,(dx+1)>>1,0,dx&1,1,dx&1);
                else JoustBlitSpan(in+((8-dx)>>1),out,(dx+1)>>1,0,dx&1,0,dx&1);
            }
        }
        }
#if defined(__AVR__) && !defined(JOUST_C_RENDER_REFERENCE)
        }
#endif
        extern void JoustCommitSpriteSlots(u16,u8,const u8 *);
        JoustCommitSpriteSlots(cell,fresh,slots);
    }
}
#endif
