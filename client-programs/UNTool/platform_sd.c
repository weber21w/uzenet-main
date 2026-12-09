#include "platform_sd.h"

static FATFS fs;
static u8 g_sd_mounted;

extern u8 rcv_spi(void);

static u8 EspSdWaitIdle(void){
    u16 remaining=65535;
    do { if(rcv_spi()==0xFF) return 1; } while(--remaining);
    g_sd_mounted=0; return 0;
}

u8 __attribute__((noinline)) EspSdMount(void){
	FRESULT res;
	if(g_sd_mounted)
		return 1;
	for(u8 i=0;i<10;i++){
		res=pf_mount(&fs);
		if(!EspSdWaitIdle()) return 0;
		if(res==FR_OK){
			g_sd_mounted=1;
			return 1;
		}
		WaitVsync(30);
	}
	return 0;
}

u8 __attribute__((noinline)) EspSdOpen(const char* path){
	FRESULT res;
	if(!EspSdMount())
		return 0;
	for(u8 i=0;i<3;i++){
		res=pf_open(path);
		if(!EspSdWaitIdle()) return 0;
		if(res==FR_OK){
			pf_lseek(0);
			if(!EspSdWaitIdle()) return 0;
			return 1;
		}
		WaitVsync(30);
	}
	return 0;
}

u16 EspSdRead(void* dst,u16 len){
	WORD br=0;
	FRESULT res=pf_read(dst,len,&br);
	if(!EspSdWaitIdle()) return 0;
	if(res!=FR_OK)
		return 0;
	return (u16)br;
}

u8 EspSdSeek(u32 pos){
	FRESULT res=pf_lseek(pos);
	if(!EspSdWaitIdle()) return 0;
	return (res==FR_OK)?1:0;
}

u8 EspSdHasExactSize(u32 bytes){
    return bytes && fs.fsize==bytes;
}

u32 EspSdFileSizeByRead(const char* path){
    return EspSdOpen(path)?fs.fsize:0;
}

#ifdef __AVR__
#include <bootlib.h>
#include "video_sync.h"
#include <avr/pgmspace.h>
#include <string.h>
#include "esp_tools.h"
#include "bootloader.h"
extern u8 EspSdBlockAddressed(void);
u8 EspToolLoaderAvailable(void){
    return EspBootloaderVersion()>=0x5006;
}
u8 __attribute__((noinline)) EspSdBootAt(u32 offset,u8 action){
    u8 buffer[512]; sdc_struct_t sd;
    if(!EspToolLoaderAvailable()) return 0;
    if(!EspSdOpen("/UN_TOOL.UZE") || !EspSdSeek(offset) || EspSdRead(buffer,16)!=16 ||
       memcmp_P(buffer,PSTR("UZEBOX"),6)) return 0;
    u32 size; memcpy(&size,buffer+8,4);
    if(!size || size>61440UL || offset+512UL+size>fs.fsize || fs.fatbase>65535UL || fs.fs_type<2) return 0;
    memset(&sd,0,sizeof(sd)); sd.bufp=buffer;
    sd.flags=SDC_FLAGS_INIT|SDC_FLAGS_CRCOFF|(EspSdBlockAddressed()?SDC_FLAGS_SDHC:0)|(fs.fs_type==3?SDC_FLAGS_FAT32:0);
    sd.csize=fs.csize; sd.fatp=fs.fatbase; sd.datap=fs.database; sd.rootp=fs.dirbase;
    sd.fclus=sd.cclus=fs.curr_clust; sd.csec=(offset/512UL)%fs.csize;
    EspToolSave(action);
    PORTA|=_BV(PA4); PORTD|=_BV(PD6);
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0); SPSR=_BV(SPI2X);
    VideoSyncBoot(&sd);
}
#endif
