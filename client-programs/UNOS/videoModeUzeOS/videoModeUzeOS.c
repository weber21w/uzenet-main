#include <avr/io.h>
#include <uzebox.h>
#include "videoModeUzeOS.h"

/* Assembly owns the framebuffer scanout and vram compatibility symbol. */
extern volatile unsigned char uzos_video_prearm_enable;
extern void ProcessFading(void);

#if UZEOS_BPP == 2
#include "uos_spi.h"
#if UZEOS_COLOR5
/* Amiga Workbench 2 default 4+4 split-palette (BBGGGRRR):
 * Bank 0 (workspace): 0=black, 1=white, 2=cool gray, 3=Workbench slate-blue
 * Bank 1 (taskbar):   0=black, 1=white, 2=deep navy, 3=Workbench orange */
uint8_t uzos_palette[4]={0x00,0xff,0xad,0xd1};
uint8_t uzos_palette_tb[4]={0x00,0xff,0x40,0x2f};

static void fill_dual_lut(uint8_t *lut_hi,uint8_t *lut_lo,const uint8_t pal[4]){
    uint16_t i;
    for(i=0;i<256u;i++){
        lut_hi[i]=pal[(i>>6)&3u];
        lut_lo[i]=pal[(i>>4)&3u];
    }
}

uint8_t UosVideoSetPaletteBank(uint8_t bank,uint8_t index,uint8_t port_color){
    uint16_t i;
    uint8_t *lut_hi,*lut_lo,*pal;
    if(bank>=2u || index>=4u)return 0;
    UosSpiWaitSafe();
    if(bank==0u){
        lut_hi=uzos_palette_lut;
        lut_lo=uzos_palette_lut_lo;
        pal=uzos_palette;
    }else{
        lut_hi=uzos_palette_tb_lut;
        lut_lo=uzos_palette_tb_lut_lo;
        pal=uzos_palette_tb;
    }
    pal[index]=port_color;
    for(i=0;i<256u;i++){
        if(((i>>6)&3u)==index)lut_hi[i]=port_color;
        if(((i>>4)&3u)==index)lut_lo[i]=port_color;
    }
    return 1;
}

uint8_t UosVideoSetPalette(uint8_t index,uint8_t port_color){
    return UosVideoSetPaletteBank(0u,index,port_color);
}
#else
uint8_t uzos_palette[4]={0x00,0xff,0xad,0x40};
uint8_t UosVideoSetPalette(uint8_t index,uint8_t port_color){
    uint8_t i;
    uint8_t *p;
    if(index>=4u)return 0;
    UosSpiWaitSafe();
    p=uzos_palette_lut+(uint16_t)index*64u;
    for(i=0;i<64u;i++)p[i]=port_color;
    uzos_palette[index]=port_color;
    return 1;
}
#endif
#endif
void InitializeVideoMode(void){
    uzos_video_prearm_enable=0;
#if UZEOS_BPP == 2
#if UZEOS_COLOR5
    fill_dual_lut(uzos_palette_lut,uzos_palette_lut_lo,uzos_palette);
    fill_dual_lut(uzos_palette_tb_lut,uzos_palette_tb_lut_lo,uzos_palette_tb);
#else
    { uint16_t i; for(i=0;i<256u;i++)uzos_palette_lut[i]=uzos_palette[i>>6]; }
#endif
#endif
}

void VideoModeVsync(void){
#if !UOS_COPROC
    /* Keep the stock DDRC fade machinery alive.  No sprites/tile work exists. */
    ProcessFading();
#endif
}
