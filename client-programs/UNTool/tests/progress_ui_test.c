#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ui_log.h"
u8 vram[86*24];
static unsigned waits,first,lines;
static u16 tick;
u16 GetVsyncCounter(void){return tick;}
void ClearVram(void){memset(vram,32,sizeof(vram));}
void WaitVsync(int n){waits+=n;}
void SetRenderingParameters(u8 f,u8 l){first=f;lines=l;}
int main(void){
 assert(!UiProgressWorkspace());
 UiProgressBegin();assert(first==112 && lines==8);unsigned before=waits;
 u8* scratch=UiProgressWorkspace();
 assert(scratch==vram+86*8 && scratch+1024<=vram+sizeof(vram));
 memset(scratch,0xDB,1024);
 UiProgressStats(0,2048);
 assert(!memcmp(vram+UI_ORIGIN_X+42,"0s",2));
 tick=600; UiProgressStats(100,200);
 assert(!memcmp(vram+UI_ORIGIN_X+42,"10s 10 KiB/s ETA 10s",18));
 assert(vram[UI_ORIGIN_X+11]=='|');
 tick=615; UiProgressStats(100,200); assert(vram[UI_ORIGIN_X+11]=='/');
 UiProgressStats(0,200); /* A new phase starts a new rate estimate. */
 tick=660; UiProgressStats(20,200);
 assert(!memcmp(vram+UI_ORIGIN_X+42,"11s 20 KiB/s ETA 9s",17));
 UiProgressUpdateCount("Check device layout",2944,3072);
 assert(!memcmp(vram+UI_ORIGIN_X+32,"2944/3072",9));
 assert(vram[UI_ORIGIN_X+41]==' ' && !memcmp(vram+UI_ORIGIN_X+42,"11s 20 KiB/s ETA 9s",17));
 UiProgressUpdateCount("A very long internal stage name",65535,65535);
 assert(!memcmp(vram+UI_ORIGIN_X+30,"65535/65535",11));
 UiProgressUpdateCount("Check layout KiB",3,3);
 assert(!memcmp(vram+UI_ORIGIN_X+14,"Check layout KiB 3/3",20));
 UiProgressUpdate("A very long stage description that must not overwrite the rate");
 assert(vram[UI_ORIGIN_X+41]==' ');
 assert(!memcmp(vram+UI_ORIGIN_X+42,"11s 20 KiB/s ETA 9s",17));
 UiProgressUpdate("CRC KiB 1024/2048");
 UiProgressUpdate("Erase");assert(waits==before);
 unsigned row=UI_ORIGIN_X+14;
 assert(!memcmp(vram+row,"Erase",5));assert(vram[row+5]==' ');
 for(unsigned n=0;n<2048;n++) UiProgressUpdate("Write 123K 124/2048");
 assert(waits==before);assert(vram[5*86+UI_ORIGIN_X+2]==' ');
 for(unsigned n=0;n<1024;n++) assert(scratch[n]==0xDB);
 UiProgressEnd();assert(first==20 && lines==192);
 assert(!UiProgressWorkspace());
 for(unsigned n=86;n<23*86;n++) assert(vram[n]==' ');
 assert(!memcmp(vram+23*86+UI_ORIGIN_X+55,"ESP:UNKNOWN",11));
 UiLogAdd("Failure");assert(!memcmp(vram+4*86+UI_ORIGIN_X+2,"Failure",7));
 for(unsigned n=0;n<25;n++) UiLogAdd_P(PSTR("log"));
 tick=65500; UiProgressBegin(); before=waits;
 tick=24; UiProgressStats(1,2); /* 60 ticks across the 16-bit wrap. */
 assert(!memcmp(vram+UI_ORIGIN_X+42,"1s 1 KiB/s ETA 1s",16));
 assert(waits==before);
 UiProgressEnd();
 UiClear(); UiProgressStats(1,2); assert(vram[UI_ORIGIN_X+42]==' ');
 puts("PASS: progress replaces row without scrolling/waits; clears stale text; restores full display and preserves final errors");
}


