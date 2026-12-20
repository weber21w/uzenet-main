#include "platform_sd.h"

static FATFS fs;
static u8 g_sd_mounted;

extern u8 rcv_spi(void);

static void EspSdWaitIdle(void){
	while(rcv_spi()!=0xFF);
}

u8 EspSdMount(void){
	FRESULT res;
	if(g_sd_mounted)
		return 1;
	for(u8 i=0;i<10;i++){
		res=pf_mount(&fs);
		EspSdWaitIdle();
		if(res==FR_OK){
			g_sd_mounted=1;
			return 1;
		}
		WaitVsync(30);
	}
	return 0;
}

u8 EspSdOpen(const char* path){
	FRESULT res;
	if(!EspSdMount())
		return 0;
	for(u8 i=0;i<3;i++){
		res=pf_open(path);
		EspSdWaitIdle();
		if(res==FR_OK){
			pf_lseek(0);
			EspSdWaitIdle();
			return 1;
		}
		WaitVsync(30);
	}
	return 0;
}

u16 EspSdRead(void* dst,u16 len){
	WORD br=0;
	FRESULT res=pf_read(dst,len,&br);
	EspSdWaitIdle();
	if(res!=FR_OK)
		return 0;
	return (u16)br;
}

u8 EspSdSeek(u32 pos){
	FRESULT res=pf_lseek(pos);
	EspSdWaitIdle();
	return (res==FR_OK)?1:0;
}

u8 EspSdHasExactSize(u32 bytes){
	u8 b;
	if(!bytes) return 0;
	if(!EspSdSeek(bytes-1UL) || EspSdRead(&b,1)!=1) return 0;
	if(!EspSdSeek(bytes)) return 0;
	return EspSdRead(&b,1)==0;
}

u32 EspSdFileSizeByRead(const char* path){
	u8 buf[64];
	u32 total=0;
	if(!EspSdOpen(path))
		return 0;
	while(1){
		u16 n=EspSdRead(buf,sizeof(buf));
		if(!n)
			break;
		total+=n;
	}
	return total;
}
