#include "../QbertCoproc.h"
#include "NativeRaster.h"
#include <avr/io.h>
#include <avr/interrupt.h>
#include <string.h>
extern u8 native_band_pixels[512],g_pal_hi[256];
NativeCanvas native_canvas={native_band_pixels,0,8,0};
u8 qbert_cp_ready,qbert_cp_error,qbert_cp_rows_last,qbert_cp_row_or,qbert_cp_decode_debug[6];
u8 qbert_verify_request,qbert_verify_error;
u16 qbert_verify_bytes,qbert_cp_transfer[4];
u8 g_repair_spans[2],g_jitter_base=255;
extern volatile u8 g_repair_active,g_aux_enabled,g_wr_row_ready,g_wr_aux_ready,g_cp_receiving;
void NativeReplayScene(void);
static inline u8 Spi(u8 v){SPDR=v;while(!(SPSR&_BV(SPIF))){}return SPDR;}
static u8 Safe(void){u8 s=SREG;cli();u16 line=g_scanline;SREG=s;return line>=250||line<=18;}
static void BeginSpi(u8 command,u16 address){
    while(!Safe())QbertUartPoll();
    (void)SPSR;(void)SPDR;GPIOR0|=1;PORTA&=~_BV(PA4);
    Spi(command);Spi(0);Spi(address>>8);Spi(address);
}
static void EndSpi(void){PORTA|=_BV(PA4);GPIOR0&=~1;}
void spiram_hw_init(void){
    DDRD|=_BV(PD6);PORTD|=_BV(PD6);DDRA|=_BV(PA4);PORTA|=_BV(PA4);
    DDRB|=_BV(PB4)|_BV(PB5)|_BV(PB7);DDRB&=~_BV(PB6);PORTB|=_BV(PB4);
    SPCR=_BV(SPE)|_BV(MSTR);SPSR=_BV(SPI2X);
    PORTA&=~_BV(PA4);Spi(1);Spi(64);PORTA|=_BV(PA4);
    PORTA&=~_BV(PA4);Spi(2);Spi(0);Spi(0);Spi(0);
    for(u16 i=0;i<16384;i++)Spi(0);PORTA|=_BV(PA4);
}
u8 QbertCoprocBegin(u8 online){
    (void)online;g_repair_active=0;g_aux_enabled=0;g_wr_row_ready=g_wr_aux_ready=0;g_cp_receiving=0;
    for(u16 i=0;i<256;i++)g_pal_hi[i]=NativePalette(i>>4);
    qbert_cp_ready=1;qbert_cp_error=0;return 1;
}
void QbertCoprocExit(void){}
void QbertCoprocCommand(const void *p,u8 n){NativeRasterCommand(&native_canvas,p,n);qbert_cp_error=native_canvas.error;}
void QbertCoprocFrameStart(u8 full){(void)full;}
void QbertCoprocDirty(s16 y,u16 h){(void)y;(void)h;}
void QbertCoprocPlanRows(void){}
u8 QbertCoprocRowChanged(s16 y,u16 h){(void)y;(void)h;return 1;}
void QbertCoprocClearRows(u8 colour){u8 p[2]={1,colour};QbertCoprocCommand(p,2);}
void QbertCoprocBoardBegin(void){}
u8 QbertCoprocBoardEnd(void){return 0;}
void QbertCoprocBoardReplay(void){}
void QbertCoprocFlush(void){}
void QbertCoprocIdleWork(void){}
u8 cp_in_safe_vblank(void){return Safe();}
static void TransferBand(u8 compare){
    for(u8 y=native_canvas.top;y<native_canvas.top+8;y++){
        u16 address=(u16)y*64;
        if(compare?g_fb_front_idx:!g_fb_front_idx)address|=0x2000;
        BeginSpi(compare?3:2,address);
        for(u8 x=0;x<64;x++){
            u8 value=NativeRasterByte(&native_canvas,y,x);
            if(compare){if(Spi(255)!=value)qbert_verify_error=1;qbert_verify_bytes++;}
            else Spi(value);
        }
        EndSpi();QbertUartPoll();
    }
}
void QbertReadbackFinished(void) __attribute__((noinline));
void QbertRepairsFinished(void) __attribute__((noinline));
void QbertReadbackFinished(void){__asm__ __volatile__("" ::: "memory");}
void QbertRepairsFinished(void){__asm__ __volatile__("" ::: "memory");}
u8 QbertCoprocPresent(void){
    for(u8 band=0;band<16;band++){
        if(band){native_canvas.top=band*8;NativeReplayScene();}
        if(native_canvas.error){qbert_cp_error=native_canvas.error;native_canvas.top=0;return 0;}
        TransferBand(0);
    }
    QbertReadbackFinished();QbertRepairsFinished();
    while(!Safe())QbertUartPoll();g_fb_front_idx^=1;
    native_canvas.top=0;qbert_cp_rows_last=128;
    qbert_cp_transfer[0]=qbert_cp_transfer[1]=8192;qbert_cp_transfer[2]=qbert_cp_transfer[3]=0;
    return 1;
}
void QbertCoprocVerifyFront(void){
    qbert_verify_error=0;qbert_verify_bytes=0;
    for(u8 band=0;band<16;band++){native_canvas.top=band*8;NativeReplayScene();TransferBand(1);}
    native_canvas.top=0;
}
