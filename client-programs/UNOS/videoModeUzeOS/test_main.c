/* Optional hardware/emulator acceptance ROM. Not the remote terminal entry. */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include <spiram.h>
#include "../kernel/bootlib_min.h"
#include "videoModeUzeOS.h"
#include "../uos_spi.h"
#include "../uos_audio.h"
#include "../gfx/uos_gfx.h"
#include "../input/uos_input.h"
#include "../cursor.h"

volatile uint8_t uos_video_test_ready;
static void release_sd(void){
    uint8_t sector[512];mb_sdc_t sd={0};sd.bufp=sector;
    (void)MBFS_Init(&sd);MBSD_Release();
}

#if UZEOS_COLOR5 && UZEOS_BPP == 2
static void draw_str_col(int16_t x,int16_t y,const char *s,uint8_t fg){
    uint8_t gy,gx,g[5];
    const char *q;
    int16_t cx;
    for(gy=0;gy<7;gy++){
        cx=x;
        for(q=s;*q;q++){
            UosGfxGlyph(*q,g);
            for(gx=0;gx<5;gx++){
                if(g[gx]&(1u<<gy)) UosGfxSetPixel((int16_t)(cx+gx),(int16_t)(y+gy),fg);
            }
            cx=(int16_t)(cx+6);
        }
    }
}

static void draw_bevel(int16_t x,int16_t y,int16_t w,int16_t h,uint8_t fill,uint8_t raised){
    UosRect r={x,y,(int16_t)(x+w),(int16_t)(y+h)};
    uint8_t tl=raised?1u:0u;
    uint8_t br=raised?0u:1u;
    UosGfxFillRect(&r,fill);
    UosGfxHLine(x,y,w,tl);
    UosGfxVLine(x,y,h,tl);
    UosGfxHLine(x,(int16_t)(y+h-1),w,br);
    UosGfxVLine((int16_t)(x+w-1),y,h,br);
}

static void draw_window(int16_t x,int16_t y,int16_t w,int16_t h,const char *title,uint8_t active){
    /* Drop shadow (1px black right/bottom) + SymbOS 3D frame */
    UosGfxHLine((int16_t)(x+2),(int16_t)(y+h),w,0);
    UosGfxVLine((int16_t)(x+w),(int16_t)(y+2),h,0);
    draw_bevel(x,y,w,h,2,1);
    /* Inner border */
    UosGfxHLine((int16_t)(x+1),(int16_t)(y+1),(int16_t)(w-2),1);
    UosGfxVLine((int16_t)(x+1),(int16_t)(y+1),(int16_t)(h-2),1);
    /* Title bar */
    {
        UosRect tb={(int16_t)(x+2),(int16_t)(y+2),(int16_t)(x+w-2),(int16_t)(y+13)};
        UosGfxFillRect(&tb,active?3u:0u);
    }
    draw_str_col((int16_t)(x+5),(int16_t)(y+4),title,1);
    /* Min / Max / Close gadgets */
    draw_bevel((int16_t)(x+w-31),(int16_t)(y+3),9,9,2,1);
    UosGfxHLine((int16_t)(x+w-29),(int16_t)(y+9),5,0);
    draw_bevel((int16_t)(x+w-21),(int16_t)(y+3),9,9,2,1);
    { UosRect sq={(int16_t)(x+w-19),(int16_t)(y+5),(int16_t)(x+w-14),(int16_t)(y+10)}; UosGfxFrameRect(&sq,0); }
    draw_bevel((int16_t)(x+w-11),(int16_t)(y+3),9,9,2,1);
    UosGfxLine((int16_t)(x+w-9),(int16_t)(y+5),(int16_t)(x+w-5),(int16_t)(y+9),0);
    UosGfxLine((int16_t)(x+w-5),(int16_t)(y+5),(int16_t)(x+w-9),(int16_t)(y+9),0);
    /* Client area */
    draw_bevel((int16_t)(x+3),(int16_t)(y+15),(int16_t)(w-6),(int16_t)(h-18),1,0);
}

static void draw_icon(int16_t x,int16_t y,const char *label){
    draw_bevel(x,y,20,16,2,1);
    { UosRect in={(int16_t)(x+3),(int16_t)(y+3),(int16_t)(x+17),(int16_t)(y+11)}; UosGfxFillRect(&in,3); }
    UosGfxHLine((int16_t)(x+5),(int16_t)(y+5),8,1);
    UosGfxHLine((int16_t)(x+5),(int16_t)(y+7),6,1);
    UosGfxHLine((int16_t)(x+6),(int16_t)(y+13),8,0);
    draw_str_col((int16_t)(x-2),(int16_t)(y+19),label,1);
}

static void draw_symbos_demo(void){
    int16_t x,y;
    UosGfxBegin();
    /* Workspace teal background (rows 0..UZEOS_TASKBAR_Y-1) */
    UosGfxClear(3);

    /* Desktop icons on left column */
    draw_icon(10,10,"Files");
    draw_icon(10,44,"Edit");
    draw_icon(10,78,"Radio");
    draw_icon(10,112,"Shell");

    /* Back window: SymbOS-style File Manager */
    draw_window(46,8,150,124,"SD:/UNOS - Files",0);
    draw_str_col(52,27,"NAME          SIZE",0);
    UosGfxHLine(50,35,140,2);
    draw_str_col(52,39,"SYMBOS.SYS    64K",0);
    { UosRect sel={50,49,184,59}; UosGfxFillRect(&sel,3); }
    draw_str_col(52,51,"UNOS_WM.APP   12K",1);
    draw_str_col(52,63,"CALC.APP       4K",0);
    draw_str_col(52,75,"EDITOR.APP     8K",0);
    draw_str_col(52,87,"MINES.APP      4K",0);
    draw_str_col(52,99,"RADIO.APP      6K",0);
    draw_str_col(52,115,"6 items  64MB free",0);
    /* Vertical scrollbar */
    draw_bevel(185,24,7,104,2,0);
    draw_bevel(186,34,5,32,2,1);

    /* Overlapping front window: Resolution & 5-clk sharpness proof */
    draw_window(102,52,178,136,"UNOS v2 - 288x216 4+4",1);
    draw_str_col(108,71,"5-CLK/PX DUAL-LUT 2BPP",0);
    draw_str_col(108,82,"288x216 = 97% EP128!",0);
    draw_str_col(108,93,"15,552 B SPI / 19-CLK",0);
    /* 1-pixel vertical stripe sharpness test (proves true 288px resolution) */
    draw_str_col(108,107,"1px stripes:",0);
    for(x=184;x<270;x++){
        for(y=106;y<116;y++) UosGfxSetPixel(x,y,(uint8_t)((x&1)?0u:1u));
    }
    /* 4-color workspace swatch bar */
    for(x=0;x<4;x++){
        UosRect sw={(int16_t)(108+x*41),122,(int16_t)(145+x*41),136};
        UosGfxFillRect(&sw,(uint8_t)x);
        UosGfxFrameRect(&sw,0);
    }
    draw_str_col(108,142,"Overlap + Clip + Copy",0);
    draw_str_col(108,153,"ESP8266 Coproc Ready!",0);
    /* SymbOS 3D buttons */
    draw_bevel(112,167,52,15,2,1); draw_str_col(126,171,"OK",0);
    draw_bevel(170,167,52,15,2,1); draw_str_col(176,171,"Apply",0);
    draw_bevel(228,167,44,15,2,1); draw_str_col(234,171,"Help",0);

    /* Start menu popup overlapping desktop & taskbar border */
    draw_bevel(2,130,86,UZEOS_TASKBAR_Y-130,2,1);
    { UosRect sh={4,132,86,144}; UosGfxFillRect(&sh,3); }
    draw_str_col(8,135,"Start Menu",1);
    draw_str_col(8,148,"Programs >",0);
    draw_str_col(8,159,"Files",0);
    draw_str_col(8,170,"Control",0);
    draw_str_col(8,181,"Remote   >",0);
    UosGfxHLine(5,191,80,0);

    /* Enterprise-128 style 4+4 Taskbar (rows UZEOS_TASKBAR_Y..UZEOS_SCREEN_H-1)
     * Uses Bank 1 palette: 0=black, 1=white, 2=royal navy, 3=bright gold! */
    {
        UosRect tb={0,UZEOS_TASKBAR_Y,UZEOS_SCREEN_W,UZEOS_SCREEN_H};
        UosGfxFillRect(&tb,2);
    }
    UosGfxHLine(0,UZEOS_TASKBAR_Y,UZEOS_SCREEN_W,1);
    /* Bright Gold Start button (impossible without 4+4 split!) */
    draw_bevel(2,(int16_t)(UZEOS_TASKBAR_Y+2),42,12,3,1);
    draw_str_col(7,(int16_t)(UZEOS_TASKBAR_Y+5),"UNOS",0);
    /* Taskbar window tabs */
    draw_bevel(48,(int16_t)(UZEOS_TASKBAR_Y+2),56,12,2,1);
    draw_str_col(54,(int16_t)(UZEOS_TASKBAR_Y+5),"Files",1);
    draw_bevel(108,(int16_t)(UZEOS_TASKBAR_Y+2),76,12,3,0);
    draw_str_col(114,(int16_t)(UZEOS_TASKBAR_Y+5),"UNOS v2",0);
    /* Tray + Clock in gold/white on navy */
    draw_bevel(242,(int16_t)(UZEOS_TASKBAR_Y+2),44,12,0,0);
    draw_str_col(248,(int16_t)(UZEOS_TASKBAR_Y+5),"17:35",3);
    UosGfxEnd();
}

int main(void){
    uint8_t banks;
    UosPointerInput pointer;
    DDRC=0xff;PORTC=0;
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    if(MBFS_HasLoader())release_sd();
    else {PORTD|=_BV(PD6);DDRD|=_BV(PD6);}
    banks=SpiRamInitGetSize();UosSpiInit();
    if(banks<2u){PORTC=0xff;for(;;){}}
    draw_symbos_demo();
    UosInputInit();
    UosCursorInit(148,96);
    UosCursorShow();
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    uos_video_test_ready=1;
    for(;;){
        UosAudioWaitFrame();
        UosAudioService();
        UosInputPoll(&pointer);
        UosCursorService(&pointer);
        UosAudioService();
    }
}
#else
int main(void){
    uint8_t y,i,banks,row[UZEOS_FB_STRIDE];
    DDRC=0xff;PORTC=0;
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    if(MBFS_HasLoader())release_sd();
    else {PORTD|=_BV(PD6);DDRD|=_BV(PD6);}
    banks=SpiRamInitGetSize();UosSpiInit();
    if(banks<2u){PORTC=0xff;for(;;){}}
    UosGfxBegin();UosGfxClear(0);
    for(i=0;i<4;i++){
        UosRect r={8+(int16_t)i*58,26,64+(int16_t)i*58,64};
        UosGfxFillRect(&r,i);
    }
    UosGfxDrawString(12,10,"UNOS 2BPP - FOUR COLORS",1);
    UosGfxDrawString(12,74,"248 X 160 / 6 CLOCK PIXELS",1);
    UosGfxDrawString(12,86,"TWO UART RX SLOTS PER LINE",1);
    UosGfxDrawString(12,98,"128K MINIMUM / 4MB SUPPORTED",1);
    UosGfxEnd();
    /* Every possible packed byte is represented repeatedly in these rows. */
    for(y=112;y<152;y++){
        for(i=0;i<UZEOS_FB_STRIDE;i++)row[i]=(uint8_t)((y-112u)*UZEOS_FB_STRIDE+i);
        UosSpiWrite(0,(uint16_t)y*UZEOS_FB_STRIDE,row,UZEOS_FB_STRIDE);
    }
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    uos_video_test_ready=1;
    for(;;){UosAudioWaitFrame();UosAudioService();}
}
#endif
