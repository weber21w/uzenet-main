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
#include "ui_log.h"
extern u8 EspSdBlockAddressed(void);
static u8 boot_error;
PGM_P EspSdBootErrorText_P(void){
    switch(boot_error){
        case 1:return PSTR("Loader: bootloader API unavailable");
        case 2:return PSTR("Loader: cannot open the file on SD");
        case 3:return PSTR("Loader: cannot seek bundled tool");
        case 4:return PSTR("Loader: short SD header read");
        case 5:return PSTR("Loader: invalid bundled ROM header");
        case 6:return PSTR("Loader: ROM size / SD layout invalid");
        case 7:return PSTR("Loader: display workspace unavailable");
        default:return PSTR("Loader: handoff did not complete");
    }
}
u8 EspToolLoaderAvailable(void){
    return EspBootloaderVersion()>=0x5006;
}
u8 __attribute__((noinline)) EspSdBootFile(const char* path,u32 offset,u8 action){
    u8 header[16]; sdc_struct_t sd;
    boot_error=1;if(!EspToolLoaderAvailable()) return 0;
    boot_error=2;if(!EspSdOpen(path)) return 0;
    boot_error=3;if(!EspSdSeek(offset)) return 0;
    boot_error=4;if(EspSdRead(header,sizeof(header))!=sizeof(header)) return 0;
    boot_error=5;if(memcmp_P(header,PSTR("UZEBOX"),6)) return 0;
    u32 size; memcpy(&size,header+8,4);
    boot_error=6;
    if(!size || size>61440UL || (u32)512+size>fs.fsize || offset>fs.fsize-512UL-size ||
       fs.fatbase>65535UL || fs.fs_type<2 || !fs.csize) return 0;
    /* Startup/menu callers already have live frames. A 512-byte sector array
     * here overflowed the ATmega644 stack. Reuse hidden VRAM instead; success
     * hands ownership to the loader and never restores/uses this UI again. */
    UiProgressBegin();UI_PRINT(14,0,"Load bundled tool");
    memset(&sd,0,sizeof(sd)); sd.bufp=UiProgressWorkspace();
    boot_error=7;if(!sd.bufp){UiProgressEnd();return 0;}
    sd.flags=SDC_FLAGS_INIT|SDC_FLAGS_CRCOFF|(EspSdBlockAddressed()?SDC_FLAGS_SDHC:0)|(fs.fs_type==3?SDC_FLAGS_FAT32:0);
    sd.csize=fs.csize; sd.fatp=fs.fatbase; sd.datap=fs.database; sd.rootp=fs.dirbase;
    sd.fclus=sd.cclus=fs.curr_clust; sd.csec=(offset/512UL)%fs.csize;
    EspToolSave(action);
    PORTA|=_BV(PA4); PORTD|=_BV(PD6);
    SPCR=_BV(SPE)|_BV(MSTR)|_BV(SPR0); SPSR=_BV(SPI2X);
    boot_error=0;
    VideoSyncBoot(&sd);
}
#endif
