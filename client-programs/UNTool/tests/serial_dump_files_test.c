#define _POSIX_C_SOURCE 200809L
#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include "third_party/fatfs/ff.h"
#include "serial_dump.h"
#include "ram_probe.h"
#include "input_keyboard.h"
#include "ui_log.h"
static int image;
static u8 ram[131072],workspace[1024] __attribute__((aligned(16)));
static u16 tick;
static char messages[8192];
u8 SerialDumpDiskInit(void){return 0;}
u8 SerialDumpReadSector(u32 n,void* out,u16 count){return pread(image,out,count,(off_t)n*512)==count;}
u8 SerialDumpWriteSector(u32 n,const void* in){tick++;return pwrite(image,in,512,(off_t)n*512)==512;}
u8 SerialDumpUartIdle(void){return 1;}
void EspUartFlushRx(void){}
u8 EspSdMount(void){return 1;}
u16 RamDetectKiB(void){return 128;}
u8 SpiRamInit(void){return 1;}
void SpiRamWriteU8(u8 b,u16 a,u8 v){ram[(u32)b*65536+a]=v;}
void SpiRamWriteFrom(u8 b,u16 a,void* p,u16 n){memcpy(ram+(u32)b*65536+a,p,n);}
void SpiRamReadInto(u8 b,u16 a,void* p,u16 n){memcpy(p,ram+(u32)b*65536+a,n);}
u16 GetVsyncCounter(void){return tick;}
u16 InputChooseAB(void){return BTN_A;}
void UiClear(void){messages[0]=0;}
void UiPrint_P(u8 x,u8 y,PGM_P text){(void)x;(void)y;assert(strlen(messages)+strlen(text)+2<sizeof(messages));strcat(messages,text);strcat(messages,"\n");}
void UiLogClear_P(PGM_P text){UiPrint_P(0,0,text);}
void UiLogAdd(const char* text){UiPrint_P(0,0,text);}
void UiLogAdd_P(PGM_P text){UiPrint_P(0,0,text);}
void UiLogWait(void){}
void UiProgressBegin(void){memset(workspace,0,sizeof(workspace));}
void UiProgressEnd(void){}
u8* UiProgressWorkspace(void){return workspace;}
void UiProgressUpdate(const char* text){(void)text;}
void UiProgressStats(u16 n,u16 total){(void)n;(void)total;}
static void seed(const char* path,const void* bytes,u16 n){
    FIL f;UINT written;assert(f_open(&f,path,FA_CREATE_NEW|FA_WRITE)==FR_OK);
    assert(f_write(&f,bytes,n,&written)==FR_OK&&written==n);assert(f_close(&f)==FR_OK);
}
static void check_file(const char* path,const void* expected,u16 n){
    FIL f;UINT read;u8 data[1024];assert(n<=sizeof(data));assert(f_open(&f,path,FA_READ)==FR_OK);
    assert(f_read(&f,data,n,&read)==FR_OK&&read==n&&!memcmp(data,expected,n));assert(f_close(&f)==FR_OK);
}
int main(int argc,char** argv){
    assert(argc==3);image=open(argv[1],O_RDWR);assert(image>=0);
    FATFS fs;assert(f_mount(&fs,"",1)==FR_OK);u8 original[1024];for(u16 n=0;n<1024;n++)original[n]=n^0xCA;
    seed("UN_TOOL.UZE",original,sizeof(original));seed("UNS0001.BIN","existing user file",18);
    f_mount(0,"",0);
    SerialDumpResume(0);SerialDumpToggleRun();assert(SerialDumpEnabled()&&SerialDumpFile()==2);
    for(u16 n=0;n<1000;n++){SerialDumpByte(DUMP_TX,n);SerialDumpByte(DUMP_RX,n^0x55);if(!(n&7))SerialDumpPoll();}
    SerialDumpToggleRun();assert(!SerialDumpEnabled()&&!SerialDumpError()&&strstr(messages,"stopped"));
    assert(f_mount(&fs,"",1)==FR_OK);check_file("UN_TOOL.UZE",original,sizeof(original));check_file("UNS0001.BIN","existing user file",18);
    FIL f;assert(f_open(&f,"UNS0002.BIN",FA_READ)==FR_OK&&f.obj.objsize==DUMP_FILE_SECTORS*512UL);
    FILE* output=fopen(argv[2],"wb");assert(output);u8 data[512];UINT n;
    /* Export full file: allocation was cleared, so no previous disk contents
     * can leak from unwritten capture space. */
    u32 total=0;for(;;){assert(f_read(&f,data,512,&n)==FR_OK);if(!n)break;assert(fwrite(data,1,n,output)==n);total+=n;}
    assert(total==DUMP_FILE_SECTORS*512UL);fclose(output);f_close(&f);f_mount(0,"",0);
    SerialDumpToggleRun();assert(SerialDumpEnabled()&&SerialDumpFile()==3);SerialDumpToggleRun();
    assert(f_mount(&fs,"",1)==FR_OK);check_file("UN_TOOL.UZE",original,sizeof(original));
    assert(f_open(&f,"FILLER.BIN",FA_CREATE_NEW|FA_WRITE)==FR_OK);
    FRESULT result=FR_DENIED;
    for(u16 mib=128;mib;mib--){result=f_expand(&f,(u32)mib*1024*1024,1);if(result==FR_OK)break;assert(result==FR_DENIED);}
    assert(result==FR_OK);assert(f_close(&f)==FR_OK);f_mount(0,"",0);
    SerialDumpToggleRun();assert(!SerialDumpEnabled()&&strstr(messages,"Not enabled"));
    assert(f_mount(&fs,"",1)==FR_OK);check_file("UN_TOOL.UZE",original,sizeof(original));check_file("UNS0001.BIN","existing user file",18);f_mount(0,"",0);close(image);
    puts("PASS: actual FatFs allocator creates/clears numbered files, preserves ROM/existing files and rejects insufficient contiguous space");
}
