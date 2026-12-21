/* SD -> SPI raw register-stream demonstration. Reusable audio modules are in the project root.
 * File stays in SPI RAM during playback; HSYNC touches only internal RAM/flash. */
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>
#include "../stream.h"
#include "../registers.h"
static FATFS fs;
static uint32_t track_bytes;
volatile uint8_t music_ready,music_error,music_banks;
volatile uint32_t music_video_frames;
static const char blank[16] PROGMEM={0};
static uint8_t read_track(uint32_t address,void *dst,uint16_t count){
    if(address>track_bytes || count>track_bytes-address)return 0;
    uint8_t *p=dst;
    while(count){
        uint32_t left=65536UL-(uint16_t)address;
        uint16_t n=left<count?left:count;
        SpiRamReadInto(address>>16,address,p,n);
        address+=n;p+=n;count-=n;
    }
    return 1;
}
static uint8_t load(void){
    uint8_t buf[64];UINT got;
    if(pf_mount(&fs)!=FR_OK)return 1;
    music_banks=SpiRamInitGetSize();if(!music_banks)return 2;
    if(pf_open("MUSIC.GBR")!=FR_OK)return 3;
    if(fs.fsize<33 || fs.fsize>((uint32_t)music_banks<<16))return 4;
    for(uint32_t at=0;at<fs.fsize;at+=got){
        uint16_t n=fs.fsize-at>64?64:fs.fsize-at;
        if(pf_read(buf,n,&got)!=FR_OK || got!=n)return 5;
        SpiRamWriteFrom(at>>16,at,buf,n);
    }
    track_bytes=fs.fsize;
    return GbStreamStart(read_track)?0:6;
}
int main(void){
    SetTileTable(blank);ClearVram();
    music_error=load();music_ready=!music_error;
    uint32_t source_clock=0,apu_clock=0;
    for(;;){
        WaitVsync(1);music_video_frames++;
        if(!music_ready)continue;
        /* Rational timing rounded to microhertz; preserve GB source tempo
         * across Uzebox's slightly faster video fields. */
        source_clock+=59727501UL;
        if(source_clock>=60054682UL){
            source_clock-=60054682UL;
            if(!GbStreamFrame()){music_error=7;music_ready=0;continue;}
        }
        apu_clock+=244142080UL; /* 512 * (1820 * 262) */
        while(apu_clock>=28636360UL){apu_clock-=28636360UL;GbRegistersTick512();}
        GbRegistersCommit();
    }
}
