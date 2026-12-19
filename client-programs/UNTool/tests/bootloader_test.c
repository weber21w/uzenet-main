#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bootloader.h"
#include "esp_tools.h"
#include "platform_sd.h"
#include "ui_log.h"
#include "input_keyboard.h"
static u8 rom[1024],meta[20],fail,loader,boots;
static u32 pos;
static u16 answer;
static char screen[512];
static u32 crc32(const u8* p,unsigned n){u32 c=0xffffffffUL;while(n--){c^=*p++;for(u8 i=0;i<8;i++)c=c>>1^((c&1)?0xedb88320UL:0);}return c^0xffffffffUL;}
static void put32(u8* p,u32 v){memcpy(p,&v,4);}
u8 EspSdOpen(const char* path){assert(!strcmp(path,"/UN_TOOL.UZE"));return !fail;}
u8 EspSdSeek(u32 p){pos=p;return 1;}
u16 EspSdRead(void* p,u16 n){
 if(fail)return 0;
 if(pos==61952UL+304&&n==20){memcpy(p,meta,n);pos+=n;return n;}
 assert(pos>=ESP_BOOTJACKER_OFFSET&&pos+n<=ESP_BOOTJACKER_OFFSET+sizeof(rom));
 memcpy(p,rom+pos-ESP_BOOTJACKER_OFFSET,n);pos+=n;return n;
}
void WaitVsync(int n){assert(n==1);}
u8 EspToolLoaderAvailable(void){return loader;}
u8 EspSdBootFile(const char* path,u32 offset,u8 action){assert(!strcmp(path,"/UN_TOOL.UZE"));assert(offset==ESP_BOOTJACKER_OFFSET&&action==ESP_TOOL_RETURN);boots++;return 0;}
void UiLogClear_P(PGM_P p){strcpy(screen,p);}
void UiLogAdd_P(PGM_P p){strcat(screen," ");strcat(screen,p);}
void UiLogAdd(const char* p){UiLogAdd_P(p);}
void UiLogWait(void){}
u16 InputChooseAB(void){return answer;}
int main(void){
 u8 h[]={0xb0,7,0x10,0xad,0x50,6};assert(EspBootloaderDecode(h)==0x5006);
 h[5]=5;assert(EspBootloaderDecode(h)==0x5005);h[4]=0x51;assert(EspBootloaderDecode(h)==0x5105);
 h[0]^=1;assert(!EspBootloaderDecode(h));memset(h,255,6);assert(!EspBootloaderDecode(h));
 char text[64];EspBootloaderStatus(text,sizeof(text));assert(strstr(text,"unknown [ffffffff]"));
 memset(rom,0,sizeof(rom));memcpy(rom,"UZEBOX",6);put32(rom+8,512);
 memcpy(meta,"UZBOOT01",8);put32(meta+8,ESP_BOOTJACKER_OFFSET-61952UL);put32(meta+12,sizeof(rom));put32(meta+16,crc32(rom,sizeof(rom)));
 assert(EspBootjackerValid());rom[650]^=1;assert(!EspBootjackerValid());rom[650]^=1;
 meta[0]^=1;assert(!EspBootjackerValid());meta[0]^=1;
 put32(meta+8,0);assert(!EspBootjackerValid());put32(meta+8,ESP_BOOTJACKER_OFFSET-61952UL);
 put32(meta+12,62000);assert(!EspBootjackerValid());put32(meta+12,sizeof(rom));
 rom[8]^=1;assert(!EspBootjackerValid());rom[8]^=1;
 fail=1;assert(!EspBootjackerValid());fail=0;
 answer=BTN_A;EspBootloaderUpgrade();assert(!boots&&strstr(screen,"Embedded upgrader cannot start"));
 loader=1;answer=BTN_B;EspBootloaderUpgrade();assert(!boots);
 answer=BTN_A;rom[650]^=1;EspBootloaderUpgrade();assert(!boots&&strstr(screen,"corrupt"));rom[650]^=1;
 EspBootloaderUpgrade();assert(boots==1);
 puts("PASS: bootloader signature/version, embedded ROM CRC/bounds, legacy guidance, cancellation and explicit launch");
}
