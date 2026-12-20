/* Program selection and asset loading for the single-file bundle.
 * GPL-3.0-or-later. Reference for src/avr/bundle.s. */
#include <uzebox.h>
#include <spiram.h>
#include <bootlib.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <util/delay.h>
#include "bundle.h"
#define BL_FN(type,address) ((type)((address)/2u))
typedef uint8_t (*FsCall)(sdc_struct_t *);
typedef void (*FsSelect)(sdc_struct_t *,uint32_t);
typedef uint32_t (*FsEntry)(sdc_struct_t *,uint8_t *);
typedef void (*FsVoid)(sdc_struct_t *);
#define bl_init     BL_FN(FsCall,0xF01Cu)
#define bl_read     BL_FN(FsCall,0xF020u)
#define bl_next     BL_FN(FsCall,0xF024u)
#define bl_root     BL_FN(FsVoid,0xF028u)
#define bl_select   BL_FN(FsSelect,0xF02Au)
#define bl_cluster  BL_FN(FsEntry,0xF02Cu)
#define bl_request  BL_FN(FsVoid,0xF030u)
uint8_t bundle_start,bundle_choice,bundle_launched;
extern u8 jungle_palette[16];
#ifdef BUNDLE_LAUNCHER
uint8_t bundle_result;
#else
#include "gameplay.h"
#endif

static void spi_sd(void){SPCR=(1<<MSTR)|(1<<SPE)|(1<<SPR0);SPSR=1<<SPI2X;}
static void spi_ram(void){SPCR=(1<<MSTR)|(1<<SPE);SPSR=1<<SPI2X;}
static uint8_t __attribute__((noinline)) fs_read(sdc_struct_t *fs){
    spi_sd();uint8_t e=bl_read(fs);spi_ram();return e;
}
static uint8_t __attribute__((noinline)) fs_next(sdc_struct_t *fs){
    spi_sd();uint8_t e=bl_next(fs);spi_ram();return e;
}
/* The card stays initialized across a reflash, so only the first program to
 * run mounts it. A cluster of zero means there is no usable handoff. */
static sdc_struct_t bundle_card;
/* The bootloader polls a starting card only 256 times, about a quarter
 * second, and each retry resets the card. Occupying part of every field while
 * it polls stretches that window to the usual one second allowance. */
static void slow_poll(void){
    static uint8_t busy;
    if(busy)return;
    busy=1;_delay_ms(8);busy=0;
}
static uint8_t open_bundle(sdc_struct_t *fs,uint8_t *sector){
    static const char name[] PROGMEM="CONTRA  UZE";
    /* Signature B0 07 10 AD, then big-endian version 5.0.06 or newer. */
    if(pgm_read_word(0xF002)!=0x07B0u || pgm_read_word(0xF004)!=0xAD10u)return 1;
    uint8_t high=pgm_read_byte(0xF006);
    if(high<0x50u || (high==0x50u && pgm_read_byte(0xF007)<6u))return 1;
    /* Keep SPI RAM deselected while the card is initialized. */
    PORTA|=1<<PA4;DDRA|=1<<PA4;
    memset(fs,0,sizeof *fs);fs->bufp=sector;
    SetUserPostVsyncCallback(slow_poll);
    uint8_t e=bl_init(fs);spi_ram();SetUserPostVsyncCallback(0);
    if(e)return 2;
    bl_root(fs);
    do{
        if(fs_read(fs))return 6;
        for(uint8_t i=0;i<16;i++){
            uint8_t *d=sector+((uint16_t)i<<5);
            if(!d[0])return 4;
            if(d[0]==0xe5 || (d[11]&0x18) || memcmp_P(d,name,11))continue;
            uint32_t cluster=bl_cluster(fs,d);
            if(!cluster)return 4;
            bl_select(fs,cluster);bundle_card=*fs;return 0;
        }
    }while(!fs_next(fs));
    return 4;
}
/* Reuse the mounted card when there is one. */
static uint8_t attach_card(sdc_struct_t *fs,uint8_t *sector){
    if(!bundle_card.bufp)return open_bundle(fs,sector);
    *fs=bundle_card;fs->bufp=sector;return 0;
}
static uint8_t seek(sdc_struct_t *fs,uint16_t sectors){
    while(sectors--)if(fs_next(fs))return 5;
    return 0;
}
static uint8_t checksum(const BundleMailbox *m){
    uint8_t v=0;const uint8_t *p=(const uint8_t*)m;
    for(uint8_t i=0;i<sizeof *m-1;i++)v^=p[i];
    return v;
}
/* One-shot: a later reset without a handoff takes the standalone path. */
uint8_t BundleAttach(void){
    BundleMailbox m;
    SpiRamReadInto(1,BUNDLE_MAILBOX,&m,sizeof m);
    SpiRamWriteU8(1,BUNDLE_MAILBOX,0);
    if(memcmp_P(m.magic,PSTR("CTR1"),4) || m.target!=(uint8_t)(uint16_t)bundle_this_record ||
       m.choice>2 || m.check!=checksum(&m))return 0;
    bundle_card=m.card;bundle_card.bufp=(uint8_t*)1; /* marks it valid */
    bundle_choice=m.choice;bundle_launched=1;
#ifdef BUNDLE_LAUNCHER
    bundle_result=m.result;
#endif
    return 1;
}
static uint8_t load_level(uint8_t *sector){
    sdc_struct_t fs;uint8_t e=attach_card(&fs,sector);
    if(!e)e=seek(&fs,(uint16_t)bundle_level_sector);
    if(e)return e;
    uint16_t address=0;uint8_t bank=0;
    for(uint16_t n=(uint16_t)bundle_level_sectors;n;n--){
        if(fs_read(&fs))return 6;
        SpiRamWriteFrom(bank,address,sector,512);
        address+=512;if(!address)bank++;
        if(n>1 && fs_next(&fs))return 5;
    }
    return 0;
}
/* sector: 672 bytes of drawing scratch, returned in its cleared state.
 * Runs before the program installs its own vsync callback. */
uint8_t BundleLoadLevel(uint8_t *sector){
    if(!SpiRamInit())return 3;
    if(BundleAttach())bundle_start=16;
    uint8_t e=load_level(sector);
    if(e && bundle_card.bufp){bundle_card.bufp=0;e=load_level(sector);}
    if(e)return e;
    SpiRamReadInto(0,0x7000,jungle_palette,16);
    memset(sector,255,672);
    return 0;
}
/* Caller has stopped raster SPI access. Returns only on failure. */
uint8_t BundleBoot(uint8_t target,uint8_t choice,uint8_t result,uint8_t *sector){
    sdc_struct_t fs;BundleMailbox m;
    uint8_t e=attach_card(&fs,sector);
    if(!e)e=seek(&fs,(uint16_t)target*BUNDLE_RECORD_SECTORS);
    if(!e && fs_read(&fs))e=6;
    if(!e && memcmp_P(sector,PSTR("UZEBOX"),6))e=7;
    if(e){
#ifdef BUNDLE_LAUNCHER
        bundle_card.bufp=0;                  /* mount again on the next try */
#endif
        return e;
    }
    memset(&m,0,sizeof m);memcpy_P(m.magic,PSTR("CTR1"),4);
    m.target=target;m.choice=choice;m.result=result;m.card=bundle_card;m.check=checksum(&m);
    SpiRamWriteFrom(1,BUNDLE_MAILBOX,&m,sizeof m);
#ifndef BUNDLE_LAUNCHER
    SpiRamWriteFrom(1,BUNDLE_CARRY,&jungle_game,sizeof jungle_game);
#endif
    UCSR0B=0;spi_sd();cli();
    bl_request(&fs);
    for(;;);
}
#ifndef BUNDLE_LAUNCHER
#include "audio/2a03.h"
#include "gameplay.h"
extern volatile u8 video_ready,runtime_ready,runtime_mode;
extern u8 network_error;
void BundleReturn(uint8_t *sector){
    if(!bundle_launched || runtime_mode || network_error)return;
    /* Foreground code never overlaps the raster interrupt, so clearing
     * video_ready is enough to take the bus. Stop logic and notes as well. */
    video_ready=0;runtime_ready=0;ApuReset();
    uint8_t result=jungle_game.boss_phase==9?1:(jungle_game.player.state==2?2:0);
    BundleBoot(0,bundle_choice,result,sector);
    /* The card went missing: carry on with this program's own menu. */
    memset(sector,255,672);
    bundle_launched=0;runtime_ready=1;video_ready=1;
}
#endif
