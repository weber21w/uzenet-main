/* Optional hardware/emulator acceptance ROM. Not the remote terminal entry. */
#include <avr/io.h>
#include <uzebox.h>
#include <spiram.h>
#include "../kernel/bootlib_min.h"
#include "videoModeUzeOS.h"
#include "../uos_spi.h"
#include "../uos_audio.h"
#include "../gfx/uos_gfx.h"

volatile uint8_t uos_video_test_ready;
static void release_sd(void){
    uint8_t sector[512];mb_sdc_t sd={0};sd.bufp=sector;
    (void)MBFS_Init(&sd);MBSD_Release();
}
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
