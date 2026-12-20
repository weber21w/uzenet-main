/* Contra launcher: record 0 of CONTRA.UZE. Draws the menu, then asks the
 * bootloader to flash the chosen level program. GPL-3.0-or-later.
 * Reference for src/avr/launcher.s. */
#include <uzebox.h>
#include <spiram.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/atomic.h>
#include <string.h>
#include "../bundle.h"
extern volatile u8 sync_phase,sync_pulse;
extern u8 jungle_palette[16];
volatile u8 video_ready,video_busy,video_misses;
volatile u8 video_bank,video_high,video_xbyte,video_row_base,video_row_limit;
/* Storage the shared mixer and UART scanout slots expect; both stay idle. */
u8 pcm_ring[512] __attribute__((aligned(256)));
volatile u16 pcm_tail,pcm_head_address;
volatile u8 pcm_underruns;
volatile u8 network_pause_rx=1;
static u8 work[64],sector[512],choice,error,level;   /* level: 0 Jungle, 1 Base */
volatile u8 launcher_ready;

#include "font.h"
static const u8 palette[16] PROGMEM={0x00,0x00,0xad,0x0e,0xff,0x0a,0xaf,0xd8,0x20,0x1c,0xea,0xd1,0x34,0x5f,0x6f,0xff};
static void text_row(u8 y,u8 top,const char *text,u8 selected){
    if(y<top || y>=top+7)return;
    u8 row=y-top,x=8;
    if(selected)work[1]=0xee;
    for(u8 i=0;i<19;i++,x+=6){
        u8 ch=pgm_read_byte(text+i);if(!ch)break;
        u8 glyph=ch>='A'&&ch<='Z'?ch-'A':(ch>='0'&&ch<='9'?ch-'0'+26:255);
        if(glyph==255)continue;
        for(u8 dx=0;dx<5;dx++)if(pgm_read_byte(menu_font+glyph*5+dx)&(1<<row))
            work[(x+dx)/2]|=(x+dx)&1?14:224;
    }
}
/* Keep foreground SPI bursts clear of the raster interrupt. */
static void bus_wait(void){while(video_ready && sync_phase && sync_pulse>=8 && sync_pulse<=233);}
static const char *error_text(void){
    switch(error){
        case 1:return PSTR("BOOTLOADER 5 NEEDED");
        case 2:return PSTR("SD CARD NOT READY");
        case 3:return PSTR("SPI RAM MISSING");
        case 4:return PSTR("CONTRA UZE MISSING");
        default:return PSTR("SD READ ERROR");
    }
}
static void draw(void){
    u8 high=video_high?0:0x80;
    for(u8 y=0;y<112;y++){
        memset(work,0x11,64);
        text_row(y,8,PSTR("CONTRA"),0);
        if(error){
            text_row(y,40,error_text(),0);
            text_row(y,64,PSTR("START TO RETRY"),0);
        }else{
            text_row(y,32,PSTR("ONE PLAYER"),choice==0);
            text_row(y,48,PSTR("TWO LOCAL PLAYERS"),choice==1);
            text_row(y,64,PSTR("TWO UZENET PLAYERS"),choice==2);
            text_row(y,80,level?PSTR("LEVEL 2 BASE"):PSTR("LEVEL 1 JUNGLE"),0);
            text_row(y,96,PSTR("ARROWS AND START"),0);
        }
        bus_wait();video_busy=1;
        SpiRamWriteFrom(0,(u16)(high+y)<<8,work,64);
        video_busy=0;
    }
    /* Scanout raises the vsync flag, so there is none while video is off. */
    if(video_ready)WaitVsync(1);
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE){
        video_high=high;video_row_base=high;video_row_limit=high+112;
    }
}
int main(void){
    UCSR0B=0;
    memcpy_P(jungle_palette,palette,16);
    PORTA|=1<<PA4;DDRA|=1<<PA4;
    video_row_limit=112;
    if(SpiRamInit()){
        if(BundleAttach()){
            choice=bundle_choice;level=bundle_result==3;
            /* Jungle cleared: straight on to the base. It has no Uzenet mode yet. */
            if(bundle_result==1 && choice<2)error=BundleBoot(2,choice,1,sector);
        }
    }
    else for(;;);
    draw();
    while(sync_phase && sync_pulse>7);
    video_ready=1;
    u16 old=0xffff;
    for(;;){
        WaitVsync(1);launcher_ready=1;
        u16 pad=ReadJoypad(0),pressed=pad&~old;old=pad;
        if(error){if(pressed&BTN_START){error=0;draw();}continue;}
        if(pressed&(BTN_UP|BTN_DOWN)){
            choice=(choice+((pressed&BTN_DOWN)?1:2))%3;if(choice==2)level=0;draw();
        }else if((pressed&(BTN_LEFT|BTN_RIGHT)) && choice<2){
            level^=1;draw();
        }else if(pressed&BTN_START){
            /* The level must not see this press as a pause. */
            while(ReadJoypad(0)&BTN_START)WaitVsync(1);
            video_ready=0;
            error=BundleBoot(1+level,choice,0,sector);
            SpiRamInit();draw();video_ready=1;
        }
    }
}
