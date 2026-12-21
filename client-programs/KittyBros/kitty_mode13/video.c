/* GPL-3.0-or-later. Mode 13 manual compositor for KittyBros.
 * Packed-pair span optimization adapted from Joust/tools/native_mode13_blit.c
 * and native_mode13_span_avr.h; shared Alec Bourque kernel scanout is unchanged
 * apart from local repair/reset integration and corrected ROM tile helpers. */
#include <stdint.h>
#include <stdbool.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "video.h"
#include "paletteTable.h"
extern uintptr_t sprites_tile_banks[4];
extern void CopyTileToRam(uint8_t rom,uint8_t ram);
uint8_t free_tile_index;

#ifdef __AVR__
#include "span_avr.h"
#endif
static inline __attribute__((always_inline)) void span(
    const uint8_t *in,uint8_t *out,uint8_t count,uint8_t leftcut,uint8_t rightcut,uint8_t flip,uint8_t shifted) {
#ifdef __AVR__
    KittyBlitSpanAvr(in,out,count,leftcut,rightcut,flip,shifted);
#else
    uint8_t previous=255;
    if(shifted && !leftcut) { previous=pgm_read_byte(in); in+=flip?-1:1; }
    for(uint8_t n=0;n<count;n++,out++) {
        uint8_t pair;
        if(shifted) {
            uint8_t next=(rightcut && n==count-1)?255:pgm_read_byte(in);
            in+=flip?-1:1;
            pair=flip?(previous&15)|(next&240):(previous>>4)|(next<<4);
            previous=next;
            if(leftcut && !n) pair|=15;
            if(rightcut && n==count-1) pair|=240;
        } else {
            pair=pgm_read_byte(in); in+=flip?-1:1;
            if(flip) pair=(pair>>4)|(pair<<4);
        }
        if(pair==255) continue;
        if((pair&15)==15 || (pair&240)==240) {
            uint8_t back=pgm_read_byte(&PaletteExtendedToStandardTable[*out]);
            if((pair&15)==15) pair=(pair&240)|(back&15);
            if((pair&240)==240) pair=(pair&15)|(back&240);
        }
        *out=pgm_read_byte(&PaletteStandardToExtendedTable[pair]);
    }
#endif
}
static __attribute__((noinline)) void fragment(const uint8_t *source,uint8_t *dest,uint8_t flags,
                     uint8_t tx,uint8_t ty,uint8_t dx,uint8_t dy) {
    uint8_t x1=tx?8-dx:0,x2=tx?8:8-dx;
    uint8_t y1=ty?8-dy:0,y2=ty?8:8-dy;
    int8_t xo=tx?-(int8_t)x1:dx,yo=ty?-(int8_t)y1:dy;
    uint8_t first=(x1+xo)&254,last=x2+xo,count=(last-first+1)>>1;
    uint8_t shifted=dx&1,leftcut=shifted && !tx,rightcut=shifted && tx;
    int8_t sx=(int8_t)first-xo;
    int8_t rowStep=(flags&SPRITE_FLIP_Y)?-4:4;
    const uint8_t *row=source+(uint16_t)((flags&SPRITE_FLIP_Y)?7-y1:y1)*4;
    uint8_t *out=dest+(uint16_t)(y1+yo)*4+(first>>1);
    uint8_t rows=y2-y1;
    /* Keep clipping/allocation state out of the AVR span's register set.
     * Specialize once per fragment, and advance pointers once per row. */
#define ROWS(flip,shift) do { \
    for(uint8_t n=0;n<rows;n++,row+=rowStep,out+=4) \
        span(row,out,count,leftcut,rightcut,flip,shift); \
} while(0)
    if(flags&SPRITE_FLIP_X) {
        row+=leftcut?3:(7-sx)>>1;
        if(shifted) ROWS(1,1); else ROWS(1,0);
    } else {
        row+=leftcut?0:sx>>1;
        if(shifted) ROWS(0,1); else ROWS(0,0);
    }
#undef ROWS
}
void BlitSprite(uint8_t flags,uint8_t tile,int16_t x,int16_t y) {
    if(x<=-8 || y<=-8 || x>=SCREEN_TILES_H*8 || y>=SCREEN_TILES_V*8) return;
    uint8_t dx=(uint16_t)x&7,dy=(uint16_t)y&7;
    int16_t bx=(x-dx)/8,by=(y-dy)/8;
    const uint8_t *source=(const uint8_t *)sprites_tile_banks[flags>>6]+(uint16_t)tile*32;
    for(uint8_t ty=0;ty<(dy?2:1);ty++) {
        int16_t wy=by+ty;
        if(wy<0 || wy>=SCREEN_TILES_V) continue;
        for(uint8_t tx=0;tx<(dx?2:1);tx++) {
            int16_t wx=bx+tx;
            if(wx<0 || wx>=SCREEN_TILES_H) continue;
            uint8_t *cell=&vram[wy*VRAM_TILES_H+wx],bt=*cell;
            if(bt>=128) {
                if(free_tile_index>=RAM_TILES_COUNT) continue;
                uint8_t next=free_tile_index++;
                ram_tiles_restore[next].addr=cell;
                ram_tiles_restore[next].tileIndex=bt;
                CopyTileToRam(bt-128,next); *cell=bt=next;
            }
            if(bt<RAM_TILES_COUNT) fragment(source,ram_tiles+(uint16_t)bt*32,flags,tx,ty,dx,dy);
        }
    }
}
/* Scanout repairs logical VRAM but retains the allocation count until the
 * foreground has begun its next frame. This also tolerates repeated frames. */
void KittyRestoreScanout(void) {
    for(uint8_t i=0;i<free_tile_index;i++) *ram_tiles_restore[i].addr=ram_tiles_restore[i].tileIndex;
}
void RestoreBackground(void) { KittyRestoreScanout(); free_tile_index=0; }
void SetPalette(const uint8_t *colors,uint8_t count) {
    for(uint16_t i=0;i<256;i++) {
        uint8_t index=i<sizeof(PaletteEncodingTable)?pgm_read_byte(&PaletteEncodingTable[i]):255;
        palette[i]=index<count?pgm_read_byte(colors+index):0;
    }
}
void InitializeVideoMode(void) { free_tile_index=0; }
void DisplayLogo(void) {}
void VideoModeVsync(void) { /* Main loop owns manual sprite preparation. */ }
