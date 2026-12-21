/* Restore Espressif FW against the real bundle: argv[1] UN_TOOL.UZE,
 * argv[2] JEDEC flash ID (hex), argv[3] output flash image, argv[4] fault
 * (none, crc, erase, write). The ROM loader is simulated over a flash array
 * that starts full of non-FF data (an installed UzeNet firmware). */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "esp_extras.h"
#include "esp_rom.h"
#include "esp_hw.h"
#include "esp_at_cmd.h"
#include "platform_sd.h"
#include "ui_log.h"
#include "input_keyboard.h"

static u8 *uze,*flash;static u32 uze_size,pos,flash_size,begin_at,begin_len,id;
static u8 workspace[1376],progress,fault,erased_all,wrote_after_failure;
static char log_text[4096];
char esp_at_version[32];
void UiClear(void){}
void UiPrint_P(u8 x,u8 y,PGM_P s){(void)x;(void)y;(void)s;}
void UiPrint(u8 x,u8 y,const char* s){(void)x;(void)y;(void)s;}
void UiCopy_P(char* out,u8 n,PGM_P s){snprintf(out,n,"%s",s);}
void UiLogClear_P(PGM_P s){log_text[0]=0;strcat(log_text,s);strcat(log_text,"\n");}
void UiLogAdd(const char* s){strcat(log_text,s);strcat(log_text,"\n");}
void UiLogAdd_P(PGM_P s){UiLogAdd(s);}
void UiLogWait(void){}
void UiProgressBegin(void){progress=1;}
void UiProgressEnd(void){progress=0;}
void UiProgressUpdate(const char* s){assert(progress&&strlen(s)<=27);}
void UiProgressStats(u16 kib,u16 total){assert(kib<=total||!total);}
u8* UiProgressWorkspace(void){return progress?workspace:0;}
u16 InputChooseAB(void){return BTN_A;}
void WaitVsync(int n){(void)n;}
u8 EspBootFlash(void){return 1;}
u8 EspBootNormal(void){return 1;}
void EspHwResetNormal(void){}
u8 EspAtReadVersion(void){strcpy(esp_at_version,"AT version:1.7.5.0");return 1;}
u8 EspSdOpen(const char* name){assert(!strcmp(name,ESP_FW_UZE_PATH));pos=0;return 1;}
u8 EspSdSeek(u32 p){pos=p;return p<=uze_size;}
u16 EspSdRead(void* out,u16 n){if(pos+n>uze_size)return 0;memcpy(out,uze+pos,n);pos+=n;return n;}
u8 EspRomFlashId(u32* out){*out=id;return 1;}
u8 EspFlashBeginWait(u32 address,u32 size,u16 frames){
    assert(!address&&size==flash_size&&frames>=14400);
    if(fault==2)return 0;
    memset(flash,0xff,flash_size);erased_all=1;return 1;
}
u8 EspFlashBegin(u32 address,u32 size){
    assert(erased_all&&!(address&4095)&&size&&size<=4096&&address+size<=flash_size);
    memset(flash+address,0xff,4096);begin_at=address;begin_len=size;return 1;
}
u8 EspFlashBlock(const u8* data,u16 len,u16 seq){
    assert(len==1024&&(u32)seq*1024<begin_len);
    if(fault==3)return 0;
    memcpy(flash+begin_at+(u32)seq*1024,data,1024);return 1;
}
void InstallerStockRun(void);
int main(int argc,char** argv){
    assert(argc==5);
    FILE* f=fopen(argv[1],"rb");assert(f);fseek(f,0,SEEK_END);uze_size=ftell(f);rewind(f);
    uze=malloc(uze_size);assert(uze&&fread(uze,1,uze_size,f)==uze_size);fclose(f);
    id=strtoul(argv[2],0,16);flash_size=1UL<<((id>>16)&255);
    flash=malloc(flash_size);for(u32 i=0;i<flash_size;i++)flash[i]=(u8)(i*13+5)|1;
    fault=!strcmp(argv[4],"crc")?1:!strcmp(argv[4],"erase")?2:!strcmp(argv[4],"write")?3:0;
    if(fault==1){u32 user1=ExU32(uze+ESP_EXTRAS_OFFSET+EX_USER1);uze[user1+1000]^=1;}
    InstallerStockRun();
    assert(!progress);
    if(fault==1)assert(strstr(log_text,"Bundled firmware missing or damaged")&&!erased_all);
    if(fault==2)assert(strstr(log_text,"Erase ESP flash"));
    if(fault==3)assert(strstr(log_text,"Write ESP flash")&&strstr(log_text,"may not boot"));
    if(!fault)assert(strstr(log_text,"SUCCESS: stock Espressif AT firmware")&&strstr(log_text,"1.7.5"));
    (void)wrote_after_failure;
    f=fopen(argv[3],"wb");assert(f&&fwrite(flash,1,flash_size,f)==flash_size);fclose(f);
    return 0;
}

/* Flash reader unavailable: ROM-loader writes, nothing to sync. */
u8 EspFlashSync(void){return 1;}
u8 EspStubFlashBegin(u32 a,u32 s){(void)a;(void)s;assert(0);return 0;}
/* The flash reader never answers MEM_BEGIN: EspStubFastWrite must reset into
 * the ROM loader and the install continues with ROM writes. */
static int quiet_resets,stub_mode_on;
void EspRomSend(u8 c,const u8* a,u16 al,const u8* b,u16 bl,u8 k){(void)c;(void)a;(void)al;(void)b;(void)bl;(void)k;}
u8 EspRomWait(u8 c,u16 f){(void)c;(void)f;return 0;}
u8 EspRomFrame(u8* d,u16 m,u16* n,u16 f){(void)d;(void)m;(void)n;(void)f;return 0;}
u8 EspRomReadReg(u32 a,u32* v){(void)a;(void)v;return 0;}
u8 EspRomChecksum(const u8* d,u16 n){u8 c=0xef;while(n--)c^=*d++;return c;}
u8 EspBootFlashQuiet(void){quiet_resets++;return 1;}
void EspRomStubMode(u8 on){if(on)stub_mode_on++;}
void EspUartFlushRx(void){}
void EspUartReopen(u32 b){(void)b;stub_mode_on+=1000;}
__attribute__((destructor)) static void check_stub_fallback(void){
    if(quiet_resets<1 || stub_mode_on){fprintf(stderr,"stub fallback: resets %d, stub mode %d\n",quiet_resets,stub_mode_on);abort();}
}
