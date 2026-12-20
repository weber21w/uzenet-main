#include <string.h>
#include <uzebox.h>
#include "terminal.h"
#include "protocol.h"
#include "memory.h"
#include "../uos_display.h"
#include "../uos_spi.h"
#include "../uos_audio.h"
#include "../cursor.h"
#include "../gfx/uos_gfx.h"
#define WIN_W (UZEOS_SCREEN_W-8u)
#define VISIBLE_COLS ((WIN_W-8u)/6u)
#define WIN_H 140u
#define CELLS_ADDR UOS_TERMINAL_CELLS_ADDR
#if CELLS_ADDR < UZEOS_FB_SIZE
#error Terminal cell store overlaps framebuffer
#endif
static uint16_t dirty_rows;
static uint8_t repaint,draw_y,wx,wy,dragging,drag_dx,drag_dy,key;
static uint8_t draw_cell;
static uint8_t view_col;
static uint8_t chosen=65; /* joypad character picker starts at A */
static uint16_t history_head,history_count,history_view;
#if UZEOS_BPP == 1
static const uint8_t pattern[8]={0,0x22,0,0x88,0,0x22,0,0x88};
#endif
static void color_pixel(uint8_t *p,uint16_t x,uint8_t color){
    if(x>=UZEOS_SCREEN_W)return;
#if UZEOS_BPP == 2
    uint8_t s=(uint8_t)((3u-(x&3u))*2u);
    p[x>>2]=(uint8_t)((p[x>>2]&~(3u<<s))|((color&3u)<<s));
#else
    if(color)p[x>>3]|=(uint8_t)(0x80u>>(x&7u));
    else p[x>>3]&=(uint8_t)~(0x80u>>(x&7u));
#endif
}
static void pixel(uint8_t *p,uint16_t x){color_pixel(p,x,1);}
static void textrow(uint8_t *p,uint16_t x,const uint8_t *s,uint8_t n,uint8_t gy,uint8_t color){
    uint8_t i,j,g[5];
    for(i=0;i<n;i++,x+=6){
        UosGfxGlyph((char)s[i],g);
        for(j=0;j<5;j++) if(x+j<wx+WIN_W-4u && (g[j]&(1u<<gy))) color_pixel(p,x+j,color);
    }
}
void UosTerminalStatus(const char *s){
    uint8_t row[60];size_t n=strlen(s);if(n>60)n=60;
    memset(row,' ',60);memcpy(row,s,n);UosSpiWrite(0,CELLS_ADDR,row,60);
    dirty_rows|=1;
}
void UosTerminalInit(void){
    uint8_t row[60],i;
    memset(row,' ',60);
    for(i=0;i<14;i++)UosSpiWrite(0,CELLS_ADDR+60u*i,row,60);
    wx=UZEOS_BPP==2?4:0;wy=14;repaint=1;draw_y=0;dirty_rows=0x3fff;
    view_col=0;
    history_head=history_count=history_view=0;
    UosTerminalStatus("CONNECTING TO UZENET SERVER");
}
void UosTerminalRow(uint8_t y,const uint8_t *s){
    if(y>=14)return;
    UosSpiWrite(0,CELLS_ADDR+60u*y,s,60);
    if(!history_view)dirty_rows|=(uint16_t)(1u<<y);
}
void UosTerminalHistory(const uint8_t *s){
    UosMemoryWrite(uos_memory.history+60UL*history_head,s,60);
    if(++history_head>=uos_memory.history_lines)history_head=0;
    if(history_count<uos_memory.history_lines)++history_count;
    if(history_view && history_view<history_count)++history_view;
}
uint8_t UosTerminalTakeKey(void){uint8_t k=key;key=0;return k;}
uint8_t UosTerminalBusy(void){return repaint || dirty_rows;}
static void draw_scanline(uint8_t y){
    uint8_t row[UZEOS_FB_STRIDE],cells[60];uint8_t ly;uint16_t x;
#if UZEOS_BPP == 2
    memset(row,0xff,sizeof row); /* blue desktop, white border/text */
#else
    memset(row,pattern[y&7],sizeof row);
#endif
    if(y<wy || y>=wy+WIN_H)goto write;
    ly=y-wy;
    /* Window x is byte aligned: multiples of four at 2bpp, eight at 1bpp. */
#if UZEOS_BPP == 2
    memset(row+(wx>>2),0x00,WIN_W/4u);
    if(ly>0 && ly<12)memset(row+(wx>>2),0xaa,WIN_W/4u);
#else
    memset(row+(wx>>3),0,46);
#endif
    for(x=wx;x<wx+WIN_W;x++){
        if(ly==0 || ly==12 || ly==WIN_H-1 || x==wx || x==wx+WIN_W-1)pixel(row,x);
    }
    if(ly>=3 && ly<10){
        static const uint8_t title[]="UZENETOS (UNOS)";
        textrow(row,wx+8,title,sizeof(title)-1,ly-3,UZEOS_BPP==2?0:1);
    }else if(ly>=16 && ly<128){
        uint8_t cy=(ly-16)>>3,gy=(ly-16)&7;
        if(gy<7){
            if(history_view){
                int32_t back=(int32_t)history_view-cy;
                if(back>0 && back<=history_count){
                    uint16_t i=(uint16_t)(((uint32_t)history_head+uos_memory.history_lines-back)%uos_memory.history_lines);
                    UosMemoryRead(uos_memory.history+60UL*i,cells,60);
                }else UosSpiRead(0,CELLS_ADDR+60u*(uint8_t)(-back),cells,60);
            }else UosSpiRead(0,CELLS_ADDR+60u*cy,cells,60);
            textrow(row,wx+4,cells+view_col,VISIBLE_COLS,gy,1);
        }
    }else if(ly>=131 && ly<138){
#if UZEOS_BPP == 2
        uint8_t help[]="START PAN X SEND Y ENTER B ERASE [ ]";
#else
        uint8_t help[]="X SEND  Y ENTER  B ERASE  L/R CHAR  SELECT HISTORY   [ ]";
#endif
        help[sizeof(help)-3]=chosen;
        textrow(row,wx+4,help,sizeof(help)-1,ly-131,1);
    }
write:
    UosSpiWrite(0,(uint16_t)y*UZEOS_FB_STRIDE,row,UZEOS_FB_STRIDE);
}
void UosTerminalService(const UosPointerInput *input){
    uint8_t n=0;
    if(input){
        int16_t px=UosCursorX(),py=UosCursorY();
#if UZEOS_BPP == 2
        if(input->raw_pressed&BTN_START){view_col=view_col?0:60u-VISIBLE_COLS;repaint=1;draw_y=0;}
#endif
        if(input->raw_pressed&BTN_SL){chosen=chosen==32?126:chosen-1;repaint=1;draw_y=0;}
        if(input->raw_pressed&BTN_SR){chosen=chosen==126?32:chosen+1;repaint=1;draw_y=0;}
        if(!key){
            if(input->key)key=input->key;
            else if(input->raw_pressed&BTN_X)key=chosen;
            else if(input->raw_pressed&BTN_Y)key=13;
            else if(input->raw_pressed&BTN_B)key=8;
        }
        if(input->raw_pressed&BTN_SELECT){history_view=history_view?0:(history_count>14?14:history_count);repaint=1;draw_y=0;}
        if(history_view && (input->raw_pressed&BTN_UP)){if(history_view<history_count)++history_view;repaint=1;draw_y=0;}
        if(history_view && (input->raw_pressed&BTN_DOWN)){--history_view;repaint=1;draw_y=0;}
        if(!dragging && (input->pressed&UOS_POINTER_PRIMARY) && py>=wy && py<wy+13 && px>=wx && px<(int16_t)(wx+WIN_W)){
            dragging=1;drag_dx=(uint8_t)(px-wx);drag_dy=(uint8_t)(py-wy);
        }
        if(!(input->buttons&UOS_POINTER_PRIMARY))dragging=0;
        if(dragging){
            int16_t nx=px-drag_dx,ny=py-drag_dy;
            uint8_t x=(uint8_t)(nx<4?0:8),y=(uint8_t)(ny<14?14:(ny>20?20:ny));
            if(x!=wx || y!=wy){wx=x;wy=y;repaint=1;draw_y=0;}
        }
    }
    if(!UosTerminalBusy())return;
    UosCursorHide();
    while(n<8 && !uos_spi_video_request && !uos_spi_video_active &&
          (!UosAudioIsEnabled() || uos_audio_bank_ready)){
        if(repaint){
            draw_scanline(draw_y++);
            if(draw_y==160){repaint=0;draw_y=0;dirty_rows=0;break;}
        }else{
            if(!draw_y){draw_cell=0;while(!(dirty_rows&(1u<<draw_cell)))++draw_cell;}
            draw_scanline(wy+16+draw_cell*8+draw_y);
            if(++draw_y==8){draw_y=0;dirty_rows&=(uint16_t)~(1u<<draw_cell);}
            if(!dirty_rows)break;
        }
        ++n;
    }
    /* Show every frame, even during a long repaint. The next slice hides it
     * first, so the save-under always matches the current framebuffer. */
    UosCursorShow();
}

