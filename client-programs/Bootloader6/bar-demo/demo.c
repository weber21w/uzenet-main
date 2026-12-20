/* Native preview of the exact candidate bar reader and rasterizer. GPL-3.0-or-later. */
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "bootlib.h"
#include "../include/uzenet_bar.h"
extern uint8_t vram[], tileset[], pal_fg[], pal_bg[], linecol[], progress_tile[];
extern volatile uint8_t icon_valid;
extern uint8_t bar_pending, bar_row;
extern const uint8_t default_theme[] PROGMEM, preview_header[] PROGMEM;
extern void WaitVsync(uint8_t count), Bar_Request(void);
extern void Graphics_Progress(uint8_t complete,uint8_t total);
extern uint16_t ReadJoypad(uint8_t player);
extern uint8_t SpiRam_Probe(void);
uint8_t res_sd_sector[512];
uint8_t demo_style, demo_height, demo_row, demo_width, demo_paused, demo_error;
static sdc_struct_t sd;

static void text(uint8_t row,uint8_t col,PGM_P s) {
    uint8_t c;
    uint16_t at=(uint16_t)row*38+col;
    while (at<912 && (c=pgm_read_byte(s++))) vram[at++]=c-32;
}
#define TEXT(r,c,s) text(r,c,PSTR(s))
static void apply(void) {
    uint8_t filled[8],empty[8];
    memset(vram,0,912);
    memcpy_P(tileset,default_theme,984);
    memset(progress_tile,0,16);progress_tile[7]=255;
    pal_fg[15]=7;pal_bg[15]=255;linecol[191]=255;bar_row=23;
    TEXT(0,1,"LOADING BAR PREVIEW");
    TEXT(3,3,"IKD");
    text(5,3,(PGM_P)preview_header+46);
    text(7,3,(PGM_P)preview_header+0x153);
    TEXT(10,3,"A:STYLE  B:HEIGHT  L/R:POSITION");
    TEXT(11,3,"START:PAUSE  UP/DOWN:PROGRESS");
    TEXT(13,3,"HEIGHT:");vram[13*38+11]='0'-32+demo_height;
    TEXT(14,3,"STYLE:");
    text(14,11,demo_style==0?PSTR("DIAGONAL"):demo_style==1?PSTR("DOTTED"):PSTR("SOLID"));
    TEXT(17,3,"LOADING...");
    for (uint8_t i=0;i<8;i++) {
        uint8_t phase=i%6;
        filled[i]=demo_style==0?((0xF0>>phase)|(0xF0<<(6-phase))):demo_style==1?(i&1?0x54:0xA8):0xFC;
        empty[i]=0;
    }
    if (demo_height>=3) filled[0]=empty[0]=filled[demo_height-1]=empty[demo_height-1]=0xFC;
    UzenetPrepareLoadingBar(demo_row,demo_height,demo_style==1?0xFF:0x3F,demo_style==1?0x80:0x09,filled,empty);
    bar_pending=1;
    Bar_Request();
    Graphics_Progress(demo_width,38);
}
int main(void) {
    memcpy_P(tileset,default_theme,984);
    sei();
    sd.bufp=res_sd_sector;FS_Init(&sd);
    if (!(SpiRam_Probe()&1)) {
        demo_error=2;TEXT(10,13,"NO SPI RAM");
        for (;;) WaitVsync(1);
    }
    demo_height=7;demo_row=21;demo_width=19;demo_paused=1;
    apply();
    uint16_t previous=0xFFFF;
    uint8_t tick=0;
    for (;;) {
        WaitVsync(1);
        uint16_t buttons=ReadJoypad(0),pressed=buttons&~previous;
        previous=buttons;
        if (pressed&8) demo_paused^=1;
        if (pressed&16) demo_width=demo_width==38?0:demo_width+1;
        if (pressed&32) demo_width=demo_width?demo_width-1:38;
        if (pressed&256) demo_style=(demo_style+1)%3;
        if (pressed&1) demo_height=demo_height==8?1:demo_height+1;
        if (pressed&1024) demo_row=demo_row==19?23:demo_row-1;
        if (pressed&2048) demo_row=demo_row==23?19:demo_row+1;
        if (pressed&(256|1|1024|2048)) apply();
        if (!demo_paused && ++tick>=12) {tick=0;demo_width=demo_width==38?0:demo_width+1;}
        Graphics_Progress(demo_width,38);
    }
}
