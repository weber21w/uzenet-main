#include <stdint.h>
#include <string.h>
#include "uos_spi.h"
#include "uos_display.h"
#include "cursor.h"

/* Eight by ten pointer. Save-under spans at most two bytes at 1bpp and three
 * at 2bpp. The monochrome path uses masks; the indexed path preserves each
 * unaffected two-bit pixel, including gray/blue backgrounds. */
#define CURSOR_W 8
#define CURSOR_H 10
#if UZEOS_BPP == 2
#define CURSOR_MAX_BYTES 3
#else
#define CURSOR_MAX_BYTES 2
#endif

/* Bit 7 is the leftmost cursor pixel. Shape bits become black; white bits are
 * cut back out afterward to retain a tiny high-contrast interior. */
static const uint8_t cursor_shape[CURSOR_H]={
    0x80,0xc0,0xe0,0xf0,0xf8,0xfc,0xe0,0xb0,0x30,0x18
};
static const uint8_t cursor_white[CURSOR_H]={
    0x00,0x00,0x40,0x60,0x70,0x78,0x40,0x00,0x00,0x00
};

static uint8_t under[CURSOR_H][CURSOR_MAX_BYTES];
static int16_t cursor_x,cursor_y;
static uint8_t cursor_drawn;
static uint8_t cursor_buttons,cursor_pressed;
static uint8_t saved_first_byte,saved_count;

static uint16_t row_addr(uint16_t y){
    return (uint16_t)(UZEOS_FB_ADDR+(uint16_t)(y*UZEOS_FB_STRIDE));
}

static int16_t clamp16(int16_t v,int16_t lo,int16_t hi){
    if(v<lo) return lo;
    if(v>hi) return hi;
    return v;
}

void UosCursorHide(void){
    uint8_t r;
    if(!cursor_drawn) return;
    for(r=0;r<CURSOR_H;r++){
        UosSpiWrite(UZEOS_FB_BANK,
                        (uint16_t)(row_addr((uint16_t)(cursor_y+r))+saved_first_byte),
                        under[r],saved_count);
    }
    cursor_drawn=0;
}

void UosCursorShow(void){
    uint8_t r;
    uint8_t first,count,shift;
    if(cursor_drawn) return;

    /* Cursor is always kept fully on-screen, so each row has identical byte
     * geometry and hide/show never needs clipping-specific restore state. */
#if UZEOS_BPP == 2
    first=(uint8_t)((uint16_t)cursor_x>>2);
    shift=(uint8_t)((uint16_t)cursor_x&3u);
    count=(uint8_t)(shift ? 3u : 2u);
#else
    first=(uint8_t)((uint16_t)cursor_x>>3);
    shift=(uint8_t)((uint16_t)cursor_x&7u);
    count=(uint8_t)(shift ? 2u : 1u);
#endif
    saved_first_byte=first;
    saved_count=count;

    for(r=0;r<CURSOR_H;r++){
        uint8_t work[CURSOR_MAX_BYTES]={0};
#if UZEOS_BPP == 1
        uint16_t word,shape,white;
#endif
        UosSpiRead(UZEOS_FB_BANK,
                       (uint16_t)(row_addr((uint16_t)(cursor_y+r))+first),
                       under[r],count);
#if UZEOS_BPP == 2
        uint8_t col;
        memcpy(work,under[r],count);
        for(col=0;col<CURSOR_W;col++){
            uint8_t bit=(uint8_t)(0x80u>>col);
            if(cursor_shape[r]&bit){
                uint8_t offset=(uint8_t)(shift+col);
                uint8_t s=(uint8_t)((3u-(offset&3u))*2u);
                uint8_t color=(cursor_white[r]&bit)?0u:1u;
                work[offset>>2]=(uint8_t)((work[offset>>2]&~(3u<<s))|(color<<s));
            }
        }
#else
        work[0]=under[r][0];
        if(count==2u) work[1]=under[r][1];

        word=(uint16_t)((uint16_t)work[0]<<8);
        if(count==2u) word|=work[1];
        shape=(uint16_t)((uint16_t)cursor_shape[r]<<(8u-shift));
        white=(uint16_t)((uint16_t)cursor_white[r]<<(8u-shift));
        word|=shape;
        word&=(uint16_t)~white;
        work[0]=(uint8_t)(word>>8);
        if(count==2u) work[1]=(uint8_t)word;
#endif

        UosSpiWrite(UZEOS_FB_BANK,
                        (uint16_t)(row_addr((uint16_t)(cursor_y+r))+first),
                        work,count);
    }
    cursor_drawn=1;
}

void UosCursorInit(int16_t x,int16_t y){
    cursor_x=clamp16(x,0,(int16_t)(UZEOS_SCREEN_W-CURSOR_W));
    cursor_y=clamp16(y,0,(int16_t)(UZEOS_SCREEN_H-CURSOR_H));
    cursor_drawn=0;
    cursor_buttons=cursor_pressed=0;
    saved_first_byte=saved_count=0;
}

void UosCursorService(const UosPointerInput *input) __attribute__((noinline, noclone));
void UosCursorService(const UosPointerInput *input){
    int16_t nx,ny;
    if(!input) return;
    cursor_buttons=input->buttons;
    cursor_pressed=input->pressed;
    if(!input->dx && !input->dy) return;
    nx=clamp16((int16_t)(cursor_x+input->dx),0,(int16_t)(UZEOS_SCREEN_W-CURSOR_W));
    ny=clamp16((int16_t)(cursor_y+input->dy),0,(int16_t)(UZEOS_SCREEN_H-CURSOR_H));
    if(nx==cursor_x && ny==cursor_y) return;
    UosCursorHide();
    cursor_x=nx;
    cursor_y=ny;
    UosCursorShow();
}

int16_t UosCursorX(void){ return cursor_x; }
int16_t UosCursorY(void){ return cursor_y; }
uint8_t UosCursorButtons(void){ return cursor_buttons; }
uint8_t UosCursorPressed(void){ return cursor_pressed; }
