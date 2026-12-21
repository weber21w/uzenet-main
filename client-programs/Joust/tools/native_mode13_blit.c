/* Pair spans specialize direction/alignment outside the pixel loop. */
#ifdef __AVR__
#include "native_mode13_span_avr.h"
#endif
static inline __attribute__((always_inline)) void JoustBlitSpan(
    const u8 *in,u8 *out,u8 count,u8 leftcut,u8 rightcut,u8 flip,u8 shifted){
#ifdef __AVR__
    JoustBlitSpanAvr(in,out,count,leftcut,rightcut,flip,shifted);
#else
    u8 previous=255;
    if(shifted && !leftcut){previous=pgm_read_byte(in);in+=flip?-1:1;}
    for(u8 n=0;n<count;n++,out++){
        u8 pair;
        if(shifted){
            u8 next=(rightcut && n==count-1)?255:pgm_read_byte(in);
            in+=flip?-1:1;
            pair=flip?(previous&15)|(next&240):(previous>>4)|(next<<4);
            previous=next;
            if(leftcut && !n)pair|=15;
            if(rightcut && n==count-1)pair|=240;
        }else{
            pair=pgm_read_byte(in);in+=flip?-1:1;
            if(flip)pair=(pair>>4)|(pair<<4);
        }
        if(pair==255)continue;
        if((pair&15)==15 || (pair&240)==240){
            u8 background=pgm_read_byte(&PaletteExtendedToStandardTable[*out]);
            if((pair&15)==15)pair=(pair&240)|(background&15);
            if((pair&240)==240)pair=(pair&15)|(background&240);
        }
        *out=pgm_read_byte(&PaletteStandardToExtendedTable[pair]);
    }
#endif
}

static inline __attribute__((always_inline)) void BlitSpriteExtended(u8 sprNo,u8 ramTileIndex,u16 tytx,u16 dydx){
#if JOUST_NATIVE_VIDEO
    extern volatile u8 joust_native_compositor_busy;
    joust_native_compositor_busy++;
#endif
    u8 flags=sprites[sprNo].flags;
    u8 dx=dydx & 255,dy=dydx >> 8,tx=tytx & 255,ty=tytx >> 8;
    u8 x1=tx?8-dx:0,x2=tx?8:8-dx;
    u8 y1=ty?8-dy:0,y2=ty?8:8-dy;
    s8 xo=tx?-(s8)x1:dx,yo=ty?-(s8)y1:dy;
    u8 first=(x1+xo)&254,last=x2+xo,count=(last-first+1)>>1;
    u8 shifted=dx&1,leftcut=shifted && !tx,rightcut=shifted && tx;
    s8 sx=(s8)first-xo;
    const u8 *src=(const u8 *)sprites_tile_banks[flags>>6]+(u16)sprites[sprNo].tileIndex*32;
    u8 *dst=&ram_tiles[(u16)ramTileIndex*32];
    for(u8 sy=y1;sy<y2;sy++){
        const u8 *row=src+(u16)((flags&SPRITE_FLIP_Y)?7-sy:sy)*4;
        u8 *out=dst+(u16)(sy+yo)*4+(first>>1);
        if(flags&SPRITE_FLIP_X){
            const u8 *in=row+(leftcut?3:(7-sx)>>1);
            if(shifted)JoustBlitSpan(in,out,count,leftcut,rightcut,1,1);
            else JoustBlitSpan(in,out,count,0,0,1,0);
        }else{
            const u8 *in=row+(leftcut?0:sx>>1);
            if(shifted)JoustBlitSpan(in,out,count,leftcut,rightcut,0,1);
            else JoustBlitSpan(in,out,count,0,0,0,0);
        }
    }
}
