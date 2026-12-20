#include <avr/io.h>
#include <uzebox.h>
#include "videoModeUzeOS.h"

/* Assembly owns the framebuffer scanout and vram compatibility symbol. */
extern volatile unsigned char uzos_video_prearm_enable;
extern void ProcessFading(void);

#if UZEOS_BPP == 2
#include "uos_spi.h"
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
void InitializeVideoMode(void){
    uzos_video_prearm_enable=0;
#if UZEOS_BPP == 2
    { uint16_t i; for(i=0;i<256u;i++)uzos_palette_lut[i]=uzos_palette[i>>6]; }
#endif
}

void VideoModeVsync(void){
    /* Keep the stock DDRC fade machinery alive.  No sprites/tile work exists. */
    ProcessFading();
}
