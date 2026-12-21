/* BL5 owns all SD/FAT transport. The game only copies sectors to SPI RAM.
 * No SPI work is performed by the interrupt-driven PSG mixer. */
#include "music.h"
#ifdef GAW_FRONTEND
#include "default/.build/frontend_music_meta.h"
#else
#include "default/.build/music_meta.h"
#endif
#include <string.h>
uint8_t music_status=MUSIC_NO_FILE;
#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#include <bootlib.h>
#include <spiram.h>
#ifdef GAW_FRONTEND
uint8_t frontend_sector[512];
volatile uint8_t frontend_fs_error;
#define sector frontend_sector
#else
extern uint8_t ram_tiles[];
#define sector ram_tiles
#endif
#define BL(a) ((a)/2u)
typedef uint8_t (*FsFn)(sdc_struct_t*);
typedef void (*RootFn)(sdc_struct_t*);
typedef uint32_t (*ClusterFn)(sdc_struct_t*,uint8_t*);
typedef void (*SelectFn)(sdc_struct_t*,uint32_t);
#ifndef GAW_FRONTEND
static sdc_struct_t bundle_fs;
static uint8_t bundle_open;
extern void bundle_service(void);
#endif
static void spi_idle(void) {
    PORTA|=_BV(PA4);DDRA|=_BV(DDA4);
    PORTD|=_BV(PD6);DDRD|=_BV(DDD6);
    DDRB|=_BV(DDB7)|_BV(DDB5);DDRB&=(uint8_t)~_BV(DDB6);
}
static void spi_speed(uint8_t sd) {
    spi_idle();SPCR=_BV(SPE)|_BV(MSTR)|(sd?_BV(SPR0):0);SPSR=_BV(SPI2X);
}
static uint8_t fs_call(sdc_struct_t *fs,uint16_t entry) {
    spi_speed(1);uint8_t r=((FsFn)entry)(fs);spi_speed(0);return r;
}
static uint8_t open_bundle(sdc_struct_t *fs) {
    if(pgm_read_word((const uint16_t*)0xf002)!=0x07b0u ||
       pgm_read_word((const uint16_t*)0xf004)!=0xad10u) return MUSIC_NO_BL5;
    /* Version bytes are major then minor, not a little-endian integer. */
    if(pgm_read_byte((const uint8_t*)0xf006)<0x50u ||
       (pgm_read_byte((const uint8_t*)0xf006)==0x50u &&
        pgm_read_byte((const uint8_t*)0xf007)<6))return MUSIC_NO_BL5;
    memset(fs,0,sizeof *fs);fs->bufp=sector;
    uint8_t fs_error=fs_call(fs,BL(0xf01c));
#ifdef GAW_FRONTEND
    frontend_fs_error=fs_error;
#endif
    if(fs_error)return MUSIC_NO_SD;
    spi_speed(1);((RootFn)BL(0xf028))(fs);spi_speed(0);
    for(uint8_t s=0;s<64;s++) {
        if(s&&fs_call(fs,BL(0xf024)))return MUSIC_NO_FILE;
        if(fs_call(fs,BL(0xf020)))return MUSIC_NO_FILE;
        for(uint8_t i=0;i<16;i++) {
            uint8_t *d=sector+(uint16_t)i*32u;
            if(!d[0])return MUSIC_NO_FILE;
            if(d[0]==0xe5||(d[11]&0x18)||memcmp_P(d,PSTR("GAW     UZE"),11))continue;
            uint32_t size=(uint32_t)d[28]|((uint32_t)d[29]<<8)|((uint32_t)d[30]<<16)|((uint32_t)d[31]<<24);
            if(size!=GAW_BUNDLE_BYTES)return MUSIC_BAD_DATA;
            uint32_t cluster=((ClusterFn)BL(0xf02c))(fs,d);
            if(!cluster)return MUSIC_NO_FILE;
            spi_speed(1);((SelectFn)BL(0xf02a))(fs,cluster);spi_speed(0);
            /* Validate the outer UZE, then seek the appended music header.
             * Next_Sector follows FAT chains; no contiguity is assumed. */
            if(fs_call(fs,BL(0xf020)))return MUSIC_BAD_DATA;
            if(memcmp_P(sector,PSTR("UZEBOX\1\0"),8))return MUSIC_BAD_DATA;
            uint32_t program=(uint32_t)sector[8]|((uint32_t)sector[9]<<8)|((uint32_t)sector[10]<<16)|((uint32_t)sector[11]<<24);
            if(!program||program>61440UL)return MUSIC_BAD_DATA;
            return MUSIC_READY;
        }
    }
    return MUSIC_NO_FILE;
}
uint8_t music_read(uint32_t address) {return SpiRamReadU8(address>>16,(uint16_t)address);}
void bundle_read_ram(uint32_t address,void *out,uint16_t bytes){SpiRamReadInto(address>>16,(uint16_t)address,out,bytes);}
void bundle_write_ram(uint32_t address,const void *data,uint16_t bytes){
    /* The kernel's old declaration lacks const; its assembly only loads src. */
    if(bytes)SpiRamWriteFrom(address>>16,(uint16_t)address,(void*)data,bytes);
}
void bundle_request(uint8_t action){
    SpiRamWriteU8(1,65532,'G');SpiRamWriteU8(1,65533,'F');
    SpiRamWriteU8(1,65534,action);SpiRamWriteU8(1,65535,action^255);
}
uint8_t bundle_take_request(void){
    uint8_t action=SpiRamReadU8(1,65534),inverse=SpiRamReadU8(1,65535);
    if(SpiRamReadU8(1,65532)!='G'||SpiRamReadU8(1,65533)!='F'||(uint8_t)(inverse^action)!=255)return 0;
    SpiRamWriteU8(1,65532,0);return action;
}
uint8_t bundle_chainload(uint8_t image){
    /* Keep raster timing during BL5's bounded SD-init polling, as at normal
     * game startup. Blank the DAC while the sector buffer borrows RAM tiles. */
    sdc_struct_t fs;uint8_t dac=DDRC;DDRC=0;PORTC=0;
    uint8_t error=open_bundle(&fs);
    if(!error){
        uint16_t target=image==2?GAME_PROGRAM_SECTOR:image?STORY_PROGRAM_SECTOR:0;
        for(uint16_t i=0;i<target;i++)if(fs_call(&fs,BL(0xf024))){error=MUSIC_BAD_DATA;break;}
        if(!error){
            if(fs_call(&fs,BL(0xf020))||memcmp_P(sector,PSTR("UZEBOX\1\0"),8))error=MUSIC_BAD_DATA;
            else {SetRenderingParameters(FIRST_RENDER_LINE,0);spi_speed(1);cli();((void (*)(sdc_struct_t*))BL(0xf030))(&fs);for(;;){}}
        }
    }
    music_status=error;DDRC=dac;return error;
}
#else
/* Native tests model the same sector and external-memory boundaries. */
#include <stdio.h>
#include <stdlib.h>
static uint8_t sector[512],external_ram[131072];
uint8_t music_read(uint32_t address) {return external_ram[address];}
void bundle_read_ram(uint32_t address,void *out,uint16_t bytes){memcpy(out,external_ram+address,bytes);}
void bundle_write_ram(uint32_t address,const void *data,uint16_t bytes){if(bytes)memcpy(external_ram+address,data,bytes);}
#endif
static uint16_t crc_byte(uint16_t crc,uint8_t b) {
    crc^=(uint16_t)b<<8;
    for(uint8_t i=0;i<8;i++)crc=(crc&0x8000)?(crc<<1)^0x1021:crc<<1;
    return crc;
}
static uint16_t word(uint16_t n) {return sector[n]|((uint16_t)sector[n+1]<<8);}
#ifndef GAW_FRONTEND
#ifndef __AVR__
static void bundle_service(void){}
#endif
uint8_t bundle_load_record(uint16_t file_sector,uint32_t destination,uint16_t bytes,uint16_t expected){
    if(!bytes||destination+bytes>131068UL)return MUSIC_BAD_DATA;
    uint16_t crc=0xffff;uint32_t start=destination;
#ifdef __AVR__
    sdc_struct_t fs;uint8_t dac=DDRC;DDRC=0;PORTC=0;
    uint8_t error=MUSIC_READY;
    if(bundle_open)fs=bundle_fs;
    else {error=open_bundle(&fs);if(error)goto done_record;bundle_fs=fs;bundle_open=1;}
    for(uint16_t i=bundle_open==2?ASSET_FILE_SECTOR:0;i<file_sector;i++){
        bundle_service();
        if(fs_call(&fs,BL(0xf024))){error=MUSIC_BAD_DATA;goto done_record;}
        /* Save a FAT cursor at the asset header, including its cluster and
         * sector. Subsequent rooms seek tens of sectors instead of hundreds. */
        if(i+1==ASSET_FILE_SECTOR){bundle_fs=fs;bundle_open=2;}
    }
#else
    const char *path=getenv("GAW_MUSIC_FILE");FILE *f=fopen(path?path:"default/GAW.UZE","rb");
    uint8_t error=MUSIC_BAD_DATA;if(!f)return MUSIC_NO_FILE;
    if(fseek(f,file_sector*512UL,SEEK_SET))goto done_record;
#endif
    while(bytes){
        bundle_service();
        uint16_t n=bytes<512?bytes:512;
#ifdef __AVR__
        if(fs_call(&fs,BL(0xf020))){error=MUSIC_BAD_DATA;goto done_record;}
        SpiRamWriteFrom(destination>>16,(uint16_t)destination,sector,n);
#else
        if(fread(sector,1,512,f)!=512)goto done_record;
        memcpy(external_ram+destination,sector,n);
#endif
        for(uint16_t i=0;i<n;i++){crc=crc_byte(crc,sector[i]);if(!(i&63))bundle_service();}
        destination+=n;bytes-=n;
#ifdef __AVR__
        if(bytes&&fs_call(&fs,BL(0xf024))){error=MUSIC_BAD_DATA;goto done_record;}
#endif
    }
    error=MUSIC_BAD_DATA;if(crc!=expected)goto done_record;
    crc=0xffff;for(uint32_t i=start;i<destination;i++){crc=crc_byte(crc,music_read(i));if(!(i&63))bundle_service();}
    if(crc==expected)error=MUSIC_READY;
done_record:
#ifdef __AVR__
    if(error)bundle_open=0;
    DDRC=dac;
#else
    fclose(f);
#endif
    return error;
}
#endif
void music_load(void) {
    uint32_t at=0;uint16_t crc=0xffff;
#ifdef __AVR__
    sdc_struct_t fs;
    music_status=open_bundle(&fs);if(music_status)return;
#ifndef GAW_FRONTEND
    bundle_fs=fs;bundle_open=1;
#endif
    if(SpiRamInitGetSize()<2){music_status=MUSIC_NO_RAM;return;}
    for(uint16_t n=0;n<MUSIC_FILE_SECTOR;n++)if(fs_call(&fs,BL(0xf024))){music_status=MUSIC_BAD_DATA;return;}
    if(fs_call(&fs,BL(0xf020))){music_status=MUSIC_BAD_DATA;return;}
#else
    const char *path=getenv("GAW_MUSIC_FILE");
    FILE *f=fopen(path?path:"default/GAW.UZE","rb");music_status=MUSIC_NO_FILE;
    if(!f)return;
    music_status=MUSIC_BAD_DATA;
    if(fseek(f,MUSIC_FILE_SECTOR*512UL,SEEK_SET)||fread(sector,1,512,f)!=512)goto done;
#endif
    music_status=MUSIC_BAD_DATA;
    if(sector[0]!='G'||sector[1]!='A'||sector[2]!='W'||sector[3]!='M'||
       sector[4]!='U'||sector[5]!='S'||sector[6]!=MUSIC_FORMAT||sector[7]||
       (word(8)|((uint32_t)word(10)<<16))!=MUSIC_BYTES||word(12)!=MUSIC_TRACKS||word(14)!=MUSIC_CRC||
       word(510)!=MUSIC_HEADER_CRC)goto done;
#ifndef GAW_FRONTEND
    if(word(172)!=MUSIC_DICTIONARY)goto done;
#endif
    for(uint16_t i=0;i<510;i++)crc=crc_byte(crc,sector[i]);
    if(crc!=MUSIC_HEADER_CRC)goto done;
    crc=0xffff;
    while(at<MUSIC_BYTES) {
#ifdef __AVR__
        if(fs_call(&fs,BL(0xf024))||fs_call(&fs,BL(0xf020)))goto done;
#else
        if(fread(sector,1,512,f)!=512)goto done;
#endif
        uint16_t n=MUSIC_BYTES-at<512?MUSIC_BYTES-at:512;
        for(uint16_t i=0;i<n;i++)crc=crc_byte(crc,sector[i]);
#ifdef __AVR__
        SpiRamWriteFrom(at>>16,(uint16_t)at,sector,n);
#else
        memcpy(external_ram+at,sector,n);
#endif
        at+=n;
    }
    if(crc!=MUSIC_CRC)goto done;
    /* Verify the actual external memory before publishing readiness. */
    crc=0xffff;
    for(at=0;at<MUSIC_BYTES;at++)crc=crc_byte(crc,music_read(at));
    if(crc==MUSIC_CRC)music_status=MUSIC_READY;
done:
#ifndef __AVR__
    fclose(f);
#endif
    return;
}
